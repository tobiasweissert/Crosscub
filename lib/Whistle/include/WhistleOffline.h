#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define WHISTLE_MODEL_BYTES 14515887u
#define WHISTLE_MODEL_SHA256 "e2ccbe2d342a8438ec9a7610809ad095acdbcc359b959202fe18dc4fef66dbb1"
/* One invocation at a time; the caller owns a read-only model and 16kHz floats.
 * read_at and cancelled must return, never throw or longjmp. */
typedef int (*WhistleRead)(void*, size_t, void*, size_t);
typedef int (*WhistleCancel)(void*);
typedef struct {
  const char* stage; /* Static label, read only from the inference worker. */
  size_t peak_bytes;
  size_t read_bytes;
} WhistleMetrics;
enum {
  WHISTLE_OK = 0,
  WHISTLE_MODEL = -1,
  WHISTLE_MEMORY = -2,
  WHISTLE_CANCELLED = -3,
  WHISTLE_AUDIO = -4,
  WHISTLE_OVERFLOW = -5
};
/* Header, codebook and tensor directory from the pinned model. Retain only
 * bytes taken from the same pass that matched WHISTLE_MODEL_SHA256. */
typedef struct {
  unsigned char bytes[196u + 112u + 533u * 44u];
} WhistleModelDirectory;
int whistle_offline_session(WhistleRead read_at, WhistleCancel cancelled, void* ctx, const float* audio, size_t samples,
                            int lang, char* text, size_t cap, WhistleMetrics* metrics,
                            const WhistleModelDirectory* verified_directory);
int whistle_offline(WhistleRead read_at, WhistleCancel cancelled, void* ctx, const float* audio, size_t samples,
                    int lang, char* text, size_t cap, WhistleMetrics* metrics);
#ifdef __cplusplus
}
#endif
