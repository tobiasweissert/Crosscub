#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
inline uint32_t clockMs = 0;
inline int micBegins = 0, micEnds = 0, micReads = 0;
inline bool powered = false, missing = false, hashFail = false, micFail = false, readFail = false, allocFail = false,
            taskFail = false;
inline int inferenceResult = 0;
inline unsigned workerStackBytes = 0;
inline void (*queued)(void*) = nullptr;
inline void* queuedArg = nullptr;
inline unsigned long millis() { return clockMs; }
inline void vTaskDelete(void*) {}
inline void vTaskDelay(unsigned n) {
  clockMs += n;
  if (queued) {
    auto f = queued;
    queued = nullptr;
    f(queuedArg);
  }
}
inline int xTaskCreate(void (*f)(void*), const char*, unsigned stackBytes, void* arg, int, void*) {
  workerStackBytes = stackBytes;
  if (taskFail) return 0;
  queued = f;
  queuedArg = arg;
  return 1;
}
#define pdPASS 1
#define pdMS_TO_TICKS(n) (n)
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
inline void (*onAlloc)() = nullptr;
inline void* heap_caps_malloc(size_t n, int) {
  if (onAlloc) onAlloc();
  return allocFail ? nullptr : std::malloc(n);
}
inline void heap_caps_free(void* p) { std::free(p); }
class HalFile {
 public:
  size_t size() const { return 14515887; }
  bool seek(size_t) { return !readFail; }
  int read(void* p, size_t n) {
    if (readFail) return -1;
    std::memset(p, 0, n);
    return n;
  }
  void close() {}
};
struct Store {
  bool openFileForRead(const char*, const char* p, HalFile&) {
    return !missing && !std::strcmp(p, "/.crosscub/models/whistle_d4.cact");
  }
};
inline Store Storage;
class Microphone {
 public:
  bool begin(uint32_t rate) {
    ++micBegins;
    powered = !micFail;
    return powered && rate == 16000;
  }
  int read(int16_t* p, size_t n, uint32_t) {
    ++micReads;
    clockMs += 8;
    for (size_t i = 0; i < n; i++) p[i] = 1000;
    return n;
  }
  void end() {
    if (powered) ++micEnds;
    powered = false;
  }
};
struct mbedtls_sha256_context {};
inline void mbedtls_sha256_init(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}
inline int mbedtls_sha256_starts(mbedtls_sha256_context*, int) { return hashFail ? -1 : 0; }
inline int mbedtls_sha256_update(mbedtls_sha256_context*, const uint8_t*, size_t) { return 0; }
inline int mbedtls_sha256_finish(mbedtls_sha256_context*, uint8_t* digest) {
  const char* hex = "e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1";
  for (int i = 0; i < 32; i++) {
    auto nib = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    digest[i] = (nib(hex[2 * i]) << 4) | nib(hex[2 * i + 1]);
  }
  return 0;
}
