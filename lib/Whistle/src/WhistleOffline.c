/* Crosscub adapter for the pinned Apache-2.0 Whistle engine. */
#include "WhistleOffline.h"

#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "WhistleMemory.h"
#include "nd_quant.h"
#include "nd_whistle.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define RAW_ALLOC(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define RAW_FREE(p) heap_caps_free(p)
#else
#define RAW_ALLOC(n) malloc(n)
#define RAW_FREE(p) free(p)
#endif
#define LIMIT 6000000u
#define TENSORS 533u
#define META sizeof(WhistleModelDirectory)
#define CACHE 174080u

typedef struct {
  jmp_buf abort;
  WhistleRead read;
  WhistleCancel cancel;
  void* user;
  void* ptr[1024];
  size_t bytes[1024], live, peak, reads;
  void* resident[TENSORS];
  unsigned char* cache;
  void* weight_scratch;
  uint32_t cached;
  nd_whistle w;
} Context;
/* Only the owned firmware worker may enter this C boundary. */
static Context* current;
static void fail(int code) { longjmp(current->abort, -code); }
static void poll(void) {
  if (current->cancel && current->cancel(current->user)) fail(WHISTLE_CANCELLED);
}
static void* allocate(size_t n, int hot) {
  Context* c = current;
  poll();
  if (!n) n = 1;
  if (n > LIMIT - c->live) fail(WHISTLE_MEMORY);
  for (size_t i = 0; i < 1024; i++)
    if (!c->ptr[i]) {
      void* p = NULL;
#ifdef ESP_PLATFORM
      // Keep headroom for I2S, SD and the UI. PSRAM remains the fallback.
      if (hot && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= n + 48u * 1024u)
        p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#else
      (void)hot;
#endif
      if (!p) p = RAW_ALLOC(n);
      if (!p) fail(WHISTLE_MEMORY);
      c->ptr[i] = p;
      c->bytes[i] = n;
      c->live += n;
      if (c->live > c->peak) c->peak = c->live;
      return p;
    }
  fail(WHISTLE_MEMORY);
  return NULL;
}
void* whistle_alloc(size_t n) { return allocate(n, 0); }

void* whistle_weight_scratch(void) {
  /* Two aligned 2048-byte weight rows and unpack lookup tables. All row
   * jobs finish before the next matrix starts, so they share one allocation. */
  if (!current->weight_scratch) current->weight_scratch = allocate(32 + 2 * 2048 + 1024 + 512, 1);
  return current->weight_scratch;
}

void* whistle_calloc(size_t n, size_t size) {
  if (size && n > SIZE_MAX / size) fail(WHISTLE_MEMORY);
  void* p = whistle_alloc(n * size);
  memset(p, 0, n * size);
  return p;
}
void whistle_free(void* p) {
  if (!p) return;
  for (size_t i = 0; i < 1024; i++)
    if (current->ptr[i] == p) {
      current->live -= current->bytes[i];
      current->ptr[i] = NULL;
      RAW_FREE(p);
      return;
    }
}
static void read_exact(size_t off, void* dst, size_t n) {
  poll();
  if (off > WHISTLE_MODEL_BYTES || n > WHISTLE_MODEL_BYTES - off) fail(WHISTLE_MODEL);
  int read_ok = current->read(current->user, off, dst, n);
  poll();
  if (!read_ok) fail(WHISTLE_MODEL);
  current->reads += n;
}
static const void* tensor(void* user, uint32_t i, uint32_t row) {
  Context* c = user;
  poll();
  if (i >= TENSORS) fail(WHISTLE_MODEL);
  const nd_tensor* t = &c->w.t[i];
  if (row != UINT32_MAX) {
    size_t padded = nd_cq_in_pad(t), packed = padded * t->bits / 8, norms = padded / t->group * 2;
    if (t->dtype != ND_DT_CQ || row >= t->shape[0] || packed + norms > CACHE) fail(WHISTLE_MODEL);
    read_exact(t->offset + row * packed, c->cache, packed);
    read_exact(t->offset + t->shape[0] * packed + row * norms, c->cache + packed, norms);
    c->cached = UINT32_MAX;
    return c->cache;
  }
  /* Non-quantized tensors may have overlapping pointer lifetimes; retain
   * those plus the tied output head. Only synchronous matmuls use cache. */
  if (i == 0 || t->dtype != ND_DT_CQ) {
    if (!c->resident[i]) {
      c->resident[i] = whistle_alloc(t->nbytes);
      read_exact(t->offset, c->resident[i], t->nbytes);
    }
    return c->resident[i];
  }
  if (t->nbytes > CACHE) fail(WHISTLE_MODEL);
  if (c->cached != i) {
    read_exact(t->offset, c->cache, t->nbytes);
    c->cached = i;
  }
  return c->cache;
}
static void validate(void* metadata) {
  uint32_t table[256], crc = ~0u;
  unsigned char buf[4096];
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t v = i;
    for (int j = 0; j < 8; j++) v = (v >> 1) ^ (0xedb88320u & (0u - (v & 1u)));
    table[i] = v;
  }
  for (size_t off = 0; off < WHISTLE_MODEL_BYTES;) {
    size_t n = WHISTLE_MODEL_BYTES - off;
    if (n > sizeof(buf)) n = sizeof(buf);
    read_exact(off, buf, n);
    /* Parse the exact directory bytes included in this validated pass. */
    if (off < META) {
      size_t kept = META - off;
      if (kept > n) kept = n;
      memcpy((unsigned char*)metadata + off, buf, kept);
    }
    for (size_t j = 0; j < n; j++) crc = table[(crc ^ buf[j]) & 255] ^ (crc >> 8);
    off += n;
  }
  if ((crc ^ ~0u) != 0x38cd5889u) fail(WHISTLE_MODEL);
}
int whistle_offline_session(WhistleRead read_at, WhistleCancel cancelled, void* ctx, const float* audio, size_t n,
                            int lang, char* text, size_t cap, WhistleMetrics* metrics,
                            const WhistleModelDirectory* verified_directory) {
  if (text && cap) text[0] = 0;
  if (!read_at || !audio || !text || cap < 3073 || n < 4000 || n > 64000 || lang < 0 || lang > 1) return WHISTLE_AUDIO;
  for (size_t i = 0; i < n; i++)
    if (!isfinite(audio[i]) || fabsf(audio[i]) > 1.f) return WHISTLE_AUDIO;
  if (current) return WHISTLE_MEMORY;
  Context* c = RAW_ALLOC(sizeof(Context));
  if (!c) return WHISTLE_MEMORY;
  memset(c, 0, sizeof(*c));
  c->read = read_at;
  c->cancel = cancelled;
  c->user = ctx;
  current = c;
  int jumped = setjmp(c->abort);
  if (!jumped) {
    if (metrics) metrics->stage = "detect";
    uint32_t first = 0, last = 0;
    if (!nd_whistle_find_speech(audio, n, 0.f, 6.f, 300, &first, &last)) fail(WHISTLE_AUDIO);
    n = last - first;
    audio += first;
    if (metrics) metrics->stage = "model";
    const void* meta = verified_directory;
    if (!meta) {
      void* scratch = whistle_alloc(META);
      validate(scratch);
      meta = scratch;
    }
    c->cache = whistle_alloc(CACHE);
    c->cached = UINT32_MAX;
    if (nd_whistle_open_reader(&c->w, meta, WHISTLE_MODEL_BYTES, tensor, c) != 0) fail(WHISTLE_MODEL);
    c->w.max_seq = 96;
    c->w.retry_langs = 0;
    c->w.accept = NULL;
    if (metrics) metrics->stage = "encode";
    uint32_t frames = nd_whistle_frames(&c->w, n), ids[96];
    float* enc = whistle_alloc((size_t)frames * c->w.d * sizeof(float));
    if (nd_whistle_encode(&c->w, audio, n, enc) != 0) fail(WHISTLE_AUDIO);
    if (metrics) metrics->stage = "decode";
    int count = nd_whistle_decode(&c->w, enc, frames, lang, ids, 96);
    if (count < 0) fail(WHISTLE_AUDIO);
    if (count >= 94) fail(WHISTLE_OVERFLOW);
    int len = nd_whistle_detok(&c->w, ids, count, text, cap);
    if (len <= 0) fail(WHISTLE_AUDIO);
    if ((size_t)len >= cap - 1) fail(WHISTLE_OVERFLOW);
    poll();
  }
  if (metrics) {
    metrics->peak_bytes = c->peak + sizeof(*c);
    metrics->read_bytes = c->reads;
  }
  for (size_t i = 0; i < 1024; i++)
    if (c->ptr[i]) RAW_FREE(c->ptr[i]);
  RAW_FREE(c);
  current = NULL;
  if (jumped) text[0] = 0;
  return -jumped;
}

int whistle_offline(WhistleRead read_at, WhistleCancel cancelled, void* ctx, const float* audio, size_t n, int lang,
                    char* text, size_t cap, WhistleMetrics* metrics) {
  return whistle_offline_session(read_at, cancelled, ctx, audio, n, lang, text, cap, metrics, NULL);
}
