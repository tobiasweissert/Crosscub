#pragma once
#ifndef SIMULATOR
#error "Simulator random adapter must never shadow the ESP32 implementation"
#endif
#include <openssl/rand.h>

#include <climits>
#include <cstddef>
#include <cstdlib>

// Keep simulator-generated clipping identifiers backed by host entropy.
inline void esp_fill_random(void* destination, size_t length) {
  auto* bytes = static_cast<unsigned char*>(destination);
  while (length) {
    const int chunk = length > static_cast<size_t>(INT_MAX) ? INT_MAX : static_cast<int>(length);
    if (RAND_bytes(bytes, chunk) != 1) std::abort();
    bytes += chunk;
    length -= static_cast<size_t>(chunk);
  }
}
