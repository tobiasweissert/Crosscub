#include "WhistleModelDownload.h"

#include <cstring>

#include "WhistleModelLease.h"
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
#include <Arduino.h>
#include <HalLuaHttp.h>
#include <HalStorage.h>
#include <WhistleOffline.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mbedtls/sha256.h>

#include "network/HttpDownloader.h"
#endif

namespace ink {
const char* WhistleModelDownload::state() const {
  // Differs per build variant.
  // cppcheck-suppress knownConditionTrueFalse
  if (!supported()) return "unavailable";
  if (busy() && cancelled_.load()) return "cancelling";
  switch (phase_.load(std::memory_order_acquire)) {
    case 1:
      return "checking";
    case 2:
      return "downloading";
    case 3:
      return "verifying";
    case 4:
      return busy() ? "verifying" : "ready";
    case 5:
      return busy() ? "checking" : "error";
    case 6:
      return busy() ? "cancelling" : "cancelled";
    default:
      return "missing";
  }
}
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
namespace {
constexpr const char* finalPath = "/.crosscub/models/whistle_d4.cact";
constexpr const char* partPath = "/.crosscub/models/whistle_d4.cact.download";
constexpr const char* backupPath = "/.crosscub/models/whistle_d4.cact.previous";
// Pending owner publication/real GitHub CDN qualification; never use latest or an HTML page.
constexpr const char* url =
    "https://github.com/tobiasweissert/Crosscub/releases/download/crosscub-v2.0.8/whistle_d4.cact";
}  // namespace
bool WhistleModelDownload::supported() { return true; }
bool WhistleModelDownload::start(bool download) {
  if (busy() || (download && !HalLuaHttp::networkEnabled()) || !whistleModel::acquire()) return false;
  download_ = download;
  error_[0] = 0;
  downloaded_.store(0);
  cancelled_.store(false);
  done_.store(false);
  phase_.store(1);
  deadline_ = millis() + 600000;
  if (xTaskCreate(worker, "whistle-model", 12288, this, 1, nullptr) != pdPASS) {
    std::strcpy(error_, "Not enough memory. Close other work and retry.");
    phase_.store(5);
    whistleModel::release();
    done_.store(true, std::memory_order_release);
    return false;
  }
  return true;
}
void WhistleModelDownload::close() {
  cancel();
  while (busy()) vTaskDelay(pdMS_TO_TICKS(1));
}
bool WhistleModelDownload::interrupted() const {
  return cancelled_.load() || !Storage.ready() || static_cast<int32_t>(millis() - deadline_) >= 0;
}
bool WhistleModelDownload::verify(const char* path) {
  HalFile file;
  if (interrupted() || !Storage.openFileForRead("MODEL", path, file) || file.size() != bytes) return false;
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  int status = mbedtls_sha256_starts(&sha, 0);
  uint8_t block[4096], digest[32] = {};
  uint32_t lastYieldMs = millis();
  for (size_t off = 0; !status && off < bytes;) {
    const size_t n = bytes - off < sizeof(block) ? bytes - off : sizeof(block);
    // Cancellation and SD state change on other tasks.
    // cppcheck-suppress knownConditionTrueFalse
    if (interrupted() || file.read(block, n) != static_cast<int>(n)) {
      status = -1;
      break;
    }
    status = mbedtls_sha256_update(&sha, block, n);
    off += n;
    // Match SDK bulk reads: let idle/UI tasks run without sleeping for every SD block.
    if (millis() - lastYieldMs >= 100) {
      vTaskDelay(1);
      lastYieldMs = millis();
    }
  }
  if (!status) status = mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (!file.close()) status = -1;
  char hex[65];
  constexpr const char* digits = "0123456789abcdef";
  for (int i = 0; i < 32; ++i) {
    hex[2 * i] = digits[digest[i] >> 4];
    hex[2 * i + 1] = digits[digest[i] & 15];
  }
  hex[64] = 0;
  return !status && !interrupted() && !std::strcmp(hex, WHISTLE_MODEL_SHA256);
}
void WhistleModelDownload::worker(void* ptr) {
  auto* self = static_cast<WhistleModelDownload*>(ptr);
  self->run();
  whistleModel::release();
  self->done_.store(true, std::memory_order_release);
  vTaskDelete(nullptr);
}
void WhistleModelDownload::run() {
  const char* failure = nullptr;
  bool ready = false, publicationStarted = false, discardPartial = false;
  do {
    if (!Storage.ready()) {
      failure = "Insert a writable SD card and retry.";
      break;
    }
    // Recover the previous name after an interrupted FAT replacement; never delete it to make room.
    if (!Storage.exists(finalPath) && Storage.exists(backupPath) && verify(backupPath)) {
      if (interrupted() || !Storage.rename(backupPath, finalPath)) {
        failure = "SD recovery uncertain. Keep model files; reinsert SD and retry.";
        break;
      }
    }
    if (verify(finalPath)) {
      ready = true;
      break;
    }
    // A valid backup wins over an invalid/torn final; never remove the only verified copy.
    if (!interrupted() && Storage.exists(backupPath) && verify(backupPath)) {
      if ((!Storage.exists(finalPath) || Storage.remove(finalPath)) && !interrupted() &&
          Storage.rename(backupPath, finalPath) && verify(finalPath)) {
        ready = true;
        break;
      }
      failure = "SD recovery uncertain. Keep model files; reinsert SD and retry.";
      break;
    }
    if (interrupted()) break;
    if (!download_) {
      failure = "Whistle model missing or corrupt. Download to repair (14.5 MB).";
      break;
    }
    if (WiFi.status() != WL_CONNECTED) {
      failure = "Connect Wi-Fi in Settings, then return and retry.";
      break;
    }
    if (!Storage.ensureDirectoryExists("/.crosscub/models")) {
      failure = "SD is read-only or unavailable. Reinsert and retry.";
      break;
    }

    HalFile partial;
    size_t offset = 0;
    if (Storage.exists(partPath)) {
      if (!Storage.openFileForRead("MODEL", partPath, partial)) {
        failure = "Cannot read partial SD download. Check card and retry.";
        break;
      }
      offset = partial.size();
      if (!partial.close()) break;
    }
    const bool staged = offset == bytes && verify(partPath);
    if (interrupted()) break;
    if (offset >= bytes && !staged) {
      if (!Storage.remove(partPath)) {
        failure = "Cannot clear corrupt SD download. Check card and retry.";
        break;
      }
      offset = 0;
    }
    if (!staged) {
      const uint64_t total = Storage.totalBytes(), used = Storage.usedBytes();
      if (total && (used > total || total - used < bytes - offset)) {
        failure = "SD full. Free at least 15 MB, then retry.";
        break;
      }
      phase_.store(2, std::memory_order_release);
      HttpDownloader::DownloadOptions options;
      options.preservePartial = true;
      options.resumePartial = true;
      options.bufferSize = 4096;
      options.maxBytes = bytes;
      options.reportUnknownLength = true;
      options.shouldCancel = [this] { return interrupted(); };
      const auto result = HttpDownloader::downloadToFile(
          url, partPath, [this](size_t n, size_t) { downloaded_.store(n); }, nullptr, "", "", options);
      if (interrupted()) break;
      if (result != HttpDownloader::OK) {
        discardPartial = result != HttpDownloader::HTTP_ERROR;
        failure = result == HttpDownloader::FILE_ERROR ? "SD write failed. Check free space/card and retry."
                                                       : "Download failed (Wi-Fi / HTTPS). Check connection and retry.";
        break;
      }
      phase_.store(3, std::memory_order_release);
      if (!verify(partPath)) {
        discardPartial = true;
        failure = "Model verification failed. Check SD / connection and retry.";
        break;
      }
    } else {
      downloaded_.store(bytes);
      phase_.store(3, std::memory_order_release);
    }
    if (interrupted()) break;
    const bool replacing = Storage.exists(finalPath);
    publicationStarted = true;
    if (replacing && (Storage.exists(backupPath) || !Storage.rename(finalPath, backupPath))) {
      failure = "SD recovery files exist or rename failed. Keep files; check SD card.";
      break;
    }
    // FAT has no atomic replace. Keep the old name until the new final has been reverified.
    // cppcheck-suppress knownConditionTrueFalse
    if (interrupted() || !Storage.rename(partPath, finalPath)) {
      if (replacing && Storage.ready() && !Storage.exists(finalPath)) Storage.rename(backupPath, finalPath);
      failure = "SD install uncertain. Keep model files; reinsert SD and retry.";
      break;
    }
    ready = verify(finalPath);
    if (!ready) {
      failure = "SD install verification failed. Keep recovery files and retry.";
      break;
    }
    if (replacing) Storage.remove(backupPath);
  } while (false);
  if (!publicationStarted && (discardPartial || ready || cancelled_.load()) && Storage.ready() &&
      Storage.exists(partPath))
    Storage.remove(partPath);
  if (cancelled_.load())
    phase_.store(6, std::memory_order_release);
  else if (ready)
    phase_.store(4, std::memory_order_release);
  else {
    std::strcpy(error_, failure ? failure : "SD removed or download timed out. Reinsert / reconnect and retry.");
    phase_.store(5, std::memory_order_release);
  }
}
#else
bool WhistleModelDownload::supported() { return false; }
bool WhistleModelDownload::start(bool) { return false; }
void WhistleModelDownload::close() { cancel(); }
#endif
}  // namespace ink
