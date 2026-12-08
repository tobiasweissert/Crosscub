#pragma once
#include <cstddef>
#include <cstdint>
struct mbedtls_sha256_context {};
inline void mbedtls_sha256_init(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}
inline int mbedtls_sha256_starts(mbedtls_sha256_context*, int) { return 0; }
inline int mbedtls_sha256_update(mbedtls_sha256_context*, const uint8_t*, size_t) { return 0; }
inline int mbedtls_sha256_finish(mbedtls_sha256_context*, uint8_t* digest) {
  const char* hex = "e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1";
  for (int i = 0; i < 32; ++i) {
    auto nib = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    digest[i] = (nib(hex[2 * i]) << 4) | nib(hex[2 * i + 1]);
  }
  return 0;
}
