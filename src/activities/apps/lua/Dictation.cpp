#include "Dictation.h"

#include <cstring>

#include "WhistleModelLease.h"
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
#include <Arduino.h>
#include <HalStorage.h>
#include <WhistleOffline.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/task.h>
#include <mbedtls/sha256.h>

#include "hal/NotesMicrophone.h"
#include "hal/NotesMicrophoneLease.h"
#endif

namespace ink {
const char* Dictation::state() const {
  if (!supported()) return "unavailable";
  if (cancelled_.load()) return busy() ? "cancelling" : "cancelled";
  switch (phase_.load(std::memory_order_acquire)) {
    case 1:
      return "loading";
    case 2:
      return "recording";
    case 3:
      return "transcribing";
    case 4:
      return busy() ? "transcribing" : "ready";
    case 5:
      return busy() ? "transcribing" : "error";
    default:
      return "idle";
  }
}
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
namespace {
struct IO {
  Dictation* owner;
  HalFile* file;
  uint32_t yieldAt;
};
constexpr const char* modelPath = "/.crosscub/models/whistle_d4.cact";
}  // namespace
bool Dictation::supported() { return true; }
bool Dictation::start(int language) {
  if (busy()) {
    std::strcpy(rejection_, "Previous dictation still finishing. Retry.");
    return false;
  }
  if (language != 0 && language != 1) {
    std::strcpy(rejection_, "Invalid language. Use 'en' or 'de'.");
    return false;
  }
  if (!whistleModel::acquire()) {
    std::strcpy(rejection_, "Whistle model busy. Wait for the download.");
    return false;
  }
  if (!notes::microphone::acquire()) {
    whistleModel::release();
    std::strcpy(rejection_, "Microphone quarantined. Restart the device.");
    return false;
  }
  language_ = language;
  text_[0] = error_[0] = rejection_[0] = 0;
  cancelled_.store(false);
  stopped_.store(false);
  done_.store(false);
  phase_.store(1);
  deadline_ = millis() + 120000;
  // Nested Xtensa engine frames exceed 24 KiB. The 64 KiB stack is allocated
  // from PSRAM because a single 64 KiB internal-RAM block may be unavailable
  // after Wi-Fi plus model download (suspected fragmentation, unproven on
  // device). WithCaps creation requires vTaskDeleteWithCaps at worker exit.
  if (xTaskCreateWithCaps(worker, "whistle", 65536, this, 1, nullptr,
                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
    std::strcpy(error_, "Not enough memory for speech worker.");
    std::strcpy(rejection_, "Not enough memory for speech worker.");
    phase_.store(5);
    notes::microphone::release(true);
    whistleModel::release();
    done_.store(true, std::memory_order_release);
    return false;
  }
  return true;
}
void Dictation::close() {
  cancel();
  // Cooperative engine cancellation never kills a task inside I2S/SD cleanup.
  while (busy()) vTaskDelay(pdMS_TO_TICKS(1));
}
int Dictation::checkCancel(void* ptr) {
  auto& io = *static_cast<IO*>(ptr);
  uint32_t now = millis();
  if (now - io.yieldAt >= 20) {
    vTaskDelay(1);
    io.yieldAt = now;
  }
  return io.owner->cancelled_.load() || static_cast<int32_t>(now - io.owner->deadline_) >= 0;
}
int Dictation::readModel(void* ptr, size_t off, void* dst, size_t n) {
  auto& io = *static_cast<IO*>(ptr);
  if (!io.file->seek(off)) return 0;
  auto* bytes = static_cast<uint8_t*>(dst);
  while (n) {
    if (checkCancel(ptr)) return 0;
    size_t count = n > 4096 ? 4096 : n;
    if (io.file->read(bytes, count) != static_cast<int>(count)) return 0;
    bytes += count;
    n -= count;
  }
  return 1;
}
void Dictation::worker(void* ptr) {
  auto* self = static_cast<Dictation*>(ptr);
  self->run();
  whistleModel::release();
  self->done_.store(true, std::memory_order_release);
  vTaskDeleteWithCaps(nullptr);
}
void Dictation::run() {
  HalFile file;
  IO io{this, &file, static_cast<uint32_t>(millis())};
  const char* failure = nullptr;
  float* audio = nullptr;
  size_t samples = 0;
  NotesMicrophone microphone;
  do {
    if (checkCancel(&io)) break;
    if (!Storage.openFileForRead("WHISTLE", modelPath, file) || file.size() != WHISTLE_MODEL_BYTES) {
      failure = "Missing/unsupported Whistle SD model.";
      break;
    }
    // Authenticate the supported geometry before any engine allocation/parser.
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    int hashStatus = mbedtls_sha256_starts(&sha, 0);
    uint8_t block[4096], digest[32] = {};
    for (size_t off = 0; !hashStatus && off < WHISTLE_MODEL_BYTES;) {
      size_t n = WHISTLE_MODEL_BYTES - off;
      if (n > sizeof(block)) n = sizeof(block);
      if (!readModel(&io, off, block, n)) {
        hashStatus = -1;
        break;
      }
      hashStatus = mbedtls_sha256_update(&sha, block, n);
      off += n;
    }
    if (!hashStatus) hashStatus = mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);
    char hex[65];
    const char* digits = "0123456789abcdef";
    for (int i = 0; i < 32; ++i) {
      hex[2 * i] = digits[digest[i] >> 4];
      hex[2 * i + 1] = digits[digest[i] & 15];
    }
    hex[64] = 0;
    if (hashStatus) {
      failure = static_cast<int32_t>(millis() - deadline_) >= 0
                    ? "Whistle model read timed out. Retry."
                    : "Whistle model read failed. Retry.";
      break;
    }
    if (std::strcmp(hex, WHISTLE_MODEL_SHA256)) {
      failure = "Corrupt/unsupported Whistle SD model.";
      break;
    }
    if (checkCancel(&io) || stopped_.load()) break;
    audio = static_cast<float*>(heap_caps_malloc(64000 * sizeof(float), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!audio) {
      failure = "Not enough PSRAM for recording.";
      break;
    }
    if (checkCancel(&io) || stopped_.load()) break;
    if (!microphone.begin(16000)) {
      failure = "Microphone unavailable.";
      break;
    }
    phase_.store(2, std::memory_order_release);
    uint32_t start = millis(), lastData = start;
    int16_t pcm[128];
    while (!stopped_.load() && !checkCancel(&io) && samples < 64000 && millis() - start < 4000) {
      const size_t bytes = microphone.read(reinterpret_cast<uint8_t*>(pcm), sizeof(pcm));
      const size_t got = bytes / sizeof(pcm[0]);
      if (bytes > sizeof(pcm) || (bytes & 1)) {
        failure = "Microphone read failed.";
        break;
      }
      if (got) lastData = millis();
      if (millis() - lastData > 500) {
        failure = "Microphone timed out.";
        break;
      }
      for (size_t i = 0; i < got && samples < 64000; ++i) audio[samples++] = pcm[i] / 32768.f;
      vTaskDelay(pdMS_TO_TICKS(1));
    }
    if (!microphone.close()) {
      failure = "Microphone cleanup failed; restart device.";
      break;
    }
    if (failure || checkCancel(&io)) break;
    if (samples < 4000) {
      failure = "Recording too short. Try again.";
      break;
    }
    phase_.store(3, std::memory_order_release);
    int rc = whistle_offline(readModel, checkCancel, &io, audio, samples, language_, text_, sizeof(text_), nullptr);
    if (rc != WHISTLE_OK) {
      failure = rc == WHISTLE_MEMORY      ? "Not enough PSRAM for speech."
                : rc == WHISTLE_MODEL     ? "Model SD read failed."
                : rc == WHISTLE_CANCELLED ? "Speech timed out/cancelled."
                : rc == WHISTLE_OVERFLOW  ? "Transcript too long. Try a shorter clip."
                                          : "No clear speech. Try again.";
    }
  } while (false);
  const bool healthy = microphone.close();
  if (!healthy) failure = "Microphone cleanup failed; restart device.";
  heap_caps_free(audio);
  file.close();
  notes::microphone::release(healthy);
  if (cancelled_.load())
    text_[0] = 0;
  else if (failure) {
    text_[0] = 0;
    std::strcpy(error_, failure);
  } else if (!text_[0])
    std::strcpy(error_, "Recording cancelled or timed out.");
  phase_.store(error_[0] ? 5 : 4, std::memory_order_release);
}
#else
bool Dictation::supported() { return false; }
bool Dictation::start(int) { return false; }
void Dictation::close() { cancel(); }
#endif
}  // namespace ink
