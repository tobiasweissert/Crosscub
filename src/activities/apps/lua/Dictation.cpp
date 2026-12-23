#include "Dictation.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "WhistleModelLease.h"
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
#include <Arduino.h>
#include <HalStorage.h>
#ifdef ESP_PLATFORM
#include <HalPowerManager.h>
#endif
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
  // Differs per build variant.
  // cppcheck-suppress knownConditionTrueFalse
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
  size_t position = 0;
  WhistleModelDirectory* directory = nullptr;
  WhistleMetrics metrics{};
  uint32_t reportAt = 0;
  uint32_t readBytes = 0;
};
constexpr const char* modelPath = "/.crosscub/models/whistle_d4.cact";
}  // namespace
bool Dictation::supported() { return true; }
bool Dictation::start(int language, bool stream) {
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
  streaming_ = stream;
  pending_.store(false);
  missed_.store(false);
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
  if (xTaskCreateWithCaps(worker, "whistle", 65536, this, 1, nullptr, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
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
  if (io.metrics.stage && now - io.reportAt >= 5000) {
    printf("[WHISTLE] stage=%s sd_kib=%lu remaining_ms=%ld\n", io.metrics.stage, (unsigned long)(io.readBytes / 1024),
           (long)(int32_t)(io.owner->deadline_ - now));
    io.reportAt = now;
  }
  if (now - io.yieldAt >= 20) {
    vTaskDelay(1);
    io.yieldAt = now;
  }
  return io.owner->cancelled_.load() || static_cast<int32_t>(now - io.owner->deadline_) >= 0;
}
int Dictation::readModel(void* ptr, size_t off, void* dst, size_t n) {
  auto& io = *static_cast<IO*>(ptr);
  if (off != io.position && !io.file->seek(off)) return 0;
  auto* bytes = static_cast<uint8_t*>(dst);
  while (n) {
    if (checkCancel(ptr)) return 0;
    size_t count = n > 4096 ? 4096 : n;
    if (io.file->read(bytes, count) != static_cast<int>(count)) return 0;
    off += count;
    io.position = off;
    io.readBytes += count;
    bytes += count;
    n -= count;
  }
  return 1;
}
// Two PSRAM PCM windows cover capture during inference. The consumer releases
// each window as soon as it has converted it into its reusable float buffer.
struct Dictation::Capture {
  Dictation* owner;
  int16_t* pcm;
  size_t length[2]{};
  std::atomic<unsigned> written{0}, consumed{0};
  std::atomic<bool> finish{false}, done{false};
  const char* error = nullptr;
  bool healthy = true;
};
void Dictation::capture(void* arg) {
  auto& c = *static_cast<Capture*>(arg);
  NotesMicrophone mic;
  if (!mic.begin(16000)) c.error = "Microphone unavailable.";
  // The third window is capture scratch. Keep the two published slots immutable
  // until the decoder has copied them, even if another phrase finishes meanwhile.
  constexpr size_t frame = 320;  // 20 ms at 16 kHz
  constexpr size_t windowSamples = 64000;
  auto* scratch = c.pcm + 2 * windowSamples;
  size_t used = 0;
  unsigned window = 0, dropped = 0, voiced = 0, quiet = 0;
  auto publish = [&]() {
    if (used >= 4000 && voiced >= 5) {
      if (window - c.consumed.load() < 2) {
        memcpy(c.pcm + (window % 2) * windowSamples, scratch, used * sizeof(*scratch));
        c.length[window % 2] = used;
        c.written.store(++window);
      } else {
        dropped += used;
        if (!c.owner->missed_.exchange(true)) printf("[WHISTLE] speech backlog full clip=%u\n", window);
      }
    }
    used = voiced = quiet = 0;
  };
  uint32_t last = millis();
  while (!c.error && !c.finish.load() && !c.owner->stopped_.load()) {
    const size_t count = frame - used % frame;
    const size_t bytes = mic.read(reinterpret_cast<uint8_t*>(scratch + used), count * sizeof(*scratch));
    if (bytes > count * sizeof(*scratch) || bytes % 2 || millis() - last > 500) {
      c.error = "Microphone read timed out or failed.";
      break;
    }
    if (!bytes) {
      vTaskDelay(1);
      continue;
    }
    last = millis();
    used += bytes / sizeof(*scratch);
    if (used % frame) continue;

    // Measure AC energy so the Sticky microphone's DC offset cannot trigger a clip.
    const auto* samples = scratch + used - frame;
    int32_t sum = 0;
    int64_t squares = 0;
    for (size_t i = 0; i < frame; ++i) {
      const int32_t v = samples[i];
      sum += v;
      squares += v * v;
    }
    constexpr int64_t minimumRms = 48;  // PCM counts, approximately -57 dBFS
    constexpr int64_t frameThreshold = minimumRms * minimumRms * frame * frame;
    if (squares * static_cast<int64_t>(frame) - static_cast<int64_t>(sum) * sum >= frameThreshold) {
      ++voiced;
      quiet = 0;
    } else {
      ++quiet;
    }
    if (!voiced && used == 20 * frame) {
      // Retain at least 180 ms of pre-roll without shifting on every frame.
      constexpr size_t preRoll = 9 * frame;
      memmove(scratch, scratch + used - preRoll, preRoll * sizeof(*scratch));
      used = preRoll;
    } else if (used == windowSamples || (voiced && quiet >= 25)) {
      publish();
    }
  }
  if (!c.error) publish();
  c.healthy = mic.close();
  printf("[WHISTLE] capture end clips=%u missed_ms=%lu status=%s\n", c.written.load(), (unsigned long)(dropped / 16),
         c.error ? c.error : "stopped");
  c.done.store(true);
  vTaskDelete(nullptr);
}

const char* Dictation::stream(void* io, float* audio, bool& healthy) {
  auto* pcm = static_cast<int16_t*>(heap_caps_malloc(3 * 64000 * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!pcm) return "Not enough PSRAM for streaming.";
  Capture c{this, pcm};
  const char* failure = nullptr;
  if (xTaskCreate(capture, "notes-mic", 4096, &c, 2, nullptr) != pdPASS) {
    failure = "Could not start microphone worker.";
  } else {
    phase_.store(2);
    unsigned next = 0;
    while (!cancelled_.load()) {
      const bool finished = c.done.load();
      if (next == c.written.load()) {
        if (finished) break;
        vTaskDelay(1);
        continue;
      }
      const size_t n = c.length[next % 2];
      const auto* samples = pcm + (next % 2) * 64000;
      int peak = 0;
      unsigned long absSum = 0;
      int32_t sum = 0;  // 64000 signed 16-bit samples fit in int32_t.
      for (size_t i = 0; i < n; ++i) {
        sum += samples[i];
        const int amplitude = std::abs(static_cast<int>(samples[i]));
        peak = std::max(peak, amplitude);
        absSum += amplitude;
      }
      const int bias = sum / static_cast<int32_t>(n);
      for (size_t i = 0; i < n; ++i) {
        const int centered = std::clamp(static_cast<int>(samples[i]) - bias, -32768, 32767);
        audio[i] = centered / 32768.f;
      }
      c.consumed.store(++next);
      while (pending_.load() && !cancelled_.load()) vTaskDelay(1);
      if (cancelled_.load()) break;
      auto& trace = *static_cast<IO*>(io);
      const uint32_t began = millis();
      trace.reportAt = began;
      trace.readBytes = 0;
      trace.metrics = {};
      printf("[WHISTLE] clip=%u samples=%u peak=%d mean_abs=%lu bias=%d\n", next, (unsigned)n, peak,
             (unsigned long)(absSum / n), bias);
#ifdef ESP_PLATFORM
      HalPowerManager::Lock inferenceSpeed;
#endif
      deadline_ = began + 120000;
      int rc = whistle_offline_session(readModel, checkCancel, io, audio, n, language_, text_, sizeof(text_),
                                       &trace.metrics, trace.directory);
      printf("[WHISTLE] clip=%u stage=%s rc=%d ms=%lu sd_kib=%lu text_bytes=%u\n", next,
             trace.metrics.stage ? trace.metrics.stage : "init", rc, (unsigned long)(millis() - began),
             (unsigned long)(trace.readBytes / 1024), (unsigned)strlen(text_));
      trace.metrics.stage = nullptr;
      if (rc == WHISTLE_OK)
        pending_.store(true);
      else if (rc != WHISTLE_AUDIO) {
        failure = rc == WHISTLE_MEMORY ? "Not enough PSRAM for speech." : "Transcription failed or timed out.";
        break;
      }
    }
    c.finish.store(true);
    while (!c.done.load()) vTaskDelay(1);
    healthy = c.healthy;
    if (!failure) failure = c.error;
  }
  heap_caps_free(pcm);
  return failure;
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
  bool streamHealthy = true;
  float* audio = nullptr;
  size_t samples = 0;
  NotesMicrophone microphone;
  do {
    if (checkCancel(&io) || stopped_.load()) break;
    if (!Storage.openFileForRead("WHISTLE", modelPath, file) || file.size() != WHISTLE_MODEL_BYTES) {
      failure = "Missing/unsupported Whistle SD model.";
      break;
    }
    printf("[WHISTLE] checking model bytes=%u\n", WHISTLE_MODEL_BYTES);
    // Authenticate the supported geometry before any engine allocation/parser.
    // The directory outlives this hash loop and all clips, so keep it in PSRAM.
    // On low memory the engine retains its original full validation path.
    if (streaming_) {
      io.directory = static_cast<WhistleModelDirectory*>(
          heap_caps_malloc(sizeof(WhistleModelDirectory), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    int hashStatus = mbedtls_sha256_starts(&sha, 0);
    uint8_t block[4096], digest[32] = {};
    for (size_t off = 0; !hashStatus && off < WHISTLE_MODEL_BYTES;) {
      size_t n = WHISTLE_MODEL_BYTES - off;
      if (n > sizeof(block)) n = sizeof(block);
      if (stopped_.load() || !readModel(&io, off, block, n)) {
        hashStatus = -1;
        break;
      }
      if (io.directory && off < sizeof(*io.directory)) {
        memcpy(io.directory->bytes + off, block, std::min(n, sizeof(*io.directory) - off));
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
    if (stopped_.load()) break;
    if (hashStatus) {
      failure = static_cast<int32_t>(millis() - deadline_) >= 0 ? "Whistle model read timed out. Retry."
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
    if (streaming_) {
      printf("[WHISTLE] verified; starting capture\n");
      failure = stream(&io, audio, streamHealthy);
      break;
    }
    if (!microphone.begin(16000)) {
      failure = "Microphone unavailable.";
      break;
    }
    phase_.store(2, std::memory_order_release);
    uint32_t startedMs = millis(), lastData = startedMs;
    int16_t pcm[128];
    while (!stopped_.load() && !checkCancel(&io) && samples < 64000 && millis() - startedMs < 4000) {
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
    int rc = whistle_offline_session(readModel, checkCancel, &io, audio, samples, language_, text_, sizeof(text_),
                                     nullptr, io.directory);
    if (rc != WHISTLE_OK) {
      failure = rc == WHISTLE_MEMORY      ? "Not enough PSRAM for speech."
                : rc == WHISTLE_MODEL     ? "Model SD read failed."
                : rc == WHISTLE_CANCELLED ? "Speech timed out/cancelled."
                : rc == WHISTLE_OVERFLOW  ? "Transcript too long. Try a shorter clip."
                                          : "No clear speech. Try again.";
    }
  } while (false);
  const bool healthy = microphone.close() && streamHealthy;
  if (!healthy) failure = "Microphone cleanup failed; restart device.";
  heap_caps_free(io.directory);
  heap_caps_free(audio);
  file.close();
  notes::microphone::release(healthy);
  if (streaming_) {
    if (failure) std::strcpy(error_, failure);
  } else if (cancelled_.load())
    text_[0] = 0;
  else if (failure) {
    text_[0] = 0;
    std::strcpy(error_, failure);
  } else if (!text_[0])
    std::strcpy(error_, "Recording cancelled or timed out.");
  printf("[WHISTLE] session end status=%s\n", cancelled_.load() ? "cancelled" : error_[0] ? error_ : "ready");
  phase_.store(error_[0] ? 5 : 4, std::memory_order_release);
}
#else
bool Dictation::supported() { return false; }
bool Dictation::start(int, bool) { return false; }
void Dictation::close() { cancel(); }
#endif
}  // namespace ink
