#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "WhistleOffline.h"
static FILE* model;
static unsigned reads, cancel_after;
static int corrupt, no_read, cancel_now, cancel_on_read;
static unsigned header_reads;
static int change_metadata_on_reread;
static int read_at(void* ctx, size_t off, void* dst, size_t n) {
  (void)ctx;
  ++reads;
  if (cancel_on_read) {
    cancel_now = 1;
    return 0;
  }
  if (no_read) return 0;
  if (!model) {
    memset(dst, 0, n);
    return 1;
  }
  if (fseek(model, (long)off, SEEK_SET) || fread(dst, 1, n, model) != n) return 0;
  if (change_metadata_on_reread && off == 0 && ++header_reads > 1) {
    /* A later SD read must not replace already-validated directory bytes. */
    ((unsigned char*)dst)[4] = 534u & 255u;
    ((unsigned char*)dst)[5] = 534u >> 8;
  }
  if (corrupt && off == 0) ((unsigned char*)dst)[0] ^= 1;
  return 1;
}
static int cancelled(void* ctx) {
  (void)ctx;
  return cancel_now || (cancel_after && reads >= cancel_after);
}
int main(int argc, char** argv) {
  float audio[64000] = {0};
  char text[3073] = "sentinel";
  WhistleMetrics m = {0};
  assert(whistle_offline(read_at, cancelled, NULL, audio, 0, 0, text, sizeof(text), &m) == WHISTLE_AUDIO);
  assert(!text[0]);
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 2, text, sizeof(text), &m) == WHISTLE_AUDIO);
  cancel_now = 1;
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 0, text, sizeof(text), &m) == WHISTLE_CANCELLED);
  assert(!text[0] && reads == 0);
  cancel_now = 0;
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 0, text, sizeof(text), &m) == WHISTLE_AUDIO);
  assert(reads == 0 && !text[0]);
  for (int i = 1600; i < 3520; ++i) audio[i] = (i & 1) ? .05f : -.05f;
  no_read = 1;
  cancel_on_read = 1;
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 0, text, sizeof(text), &m) == WHISTLE_CANCELLED);
  cancel_on_read = 0;
  cancel_now = 0;
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 0, text, sizeof(text), &m) == WHISTLE_MODEL);
  no_read = 0;
  assert(whistle_offline(read_at, cancelled, NULL, audio, 64000, 0, text, sizeof(text), &m) == WHISTLE_MODEL);
  assert(!text[0]);
  puts("Offline invalid audio/language, queued cancellation, short/corrupt model: PASS");
  if (argc == 1) return 0;
  assert(argc == 3);
  model = fopen(argv[1], "rb");
  assert(model);
  FILE* clip = fopen(argv[2], "rb");
  assert(clip);
  short pcm[64000];
  size_t n = fread(pcm, sizeof(short), 64000, clip);
  fclose(clip);
  for (size_t i = 0; i < n; i++) audio[i] = pcm[i] / 32768.f;
  corrupt = 1;
  assert(whistle_offline(read_at, cancelled, NULL, audio, n, 0, text, sizeof(text), &m) == WHISTLE_MODEL);
  corrupt = 0;
  reads = 0;
  cancel_after = 4000;
  assert(whistle_offline(read_at, cancelled, NULL, audio, n, 0, text, sizeof(text), &m) == WHISTLE_CANCELLED);
  assert(!text[0]);
  cancel_after = 0;
  WhistleModelDirectory directory;
  rewind(model);
  assert(fread(&directory, 1, sizeof(directory), model) == sizeof(directory));
  char first_text[3073];
  size_t first_bytes = 0;
  change_metadata_on_reread = 1;
  for (int iteration = 0; iteration < 2; iteration++) {
    reads = header_reads = 0;
    int rc = whistle_offline_session(read_at, cancelled, NULL, audio, n, 0, text, sizeof(text), &m,
                                     iteration ? &directory : NULL);
    printf("rc=%d transcript=%s reads=%u peak=%zu read_bytes=%zu\n", rc, text, reads, m.peak_bytes, m.read_bytes);
    assert(rc == 0 && header_reads == (iteration ? 0u : 1u));
    if (!iteration) {
      strcpy(first_text, text);
      first_bytes = m.read_bytes;
    } else {
      assert(strcmp(first_text, text) == 0);
      assert(first_bytes - m.read_bytes == WHISTLE_MODEL_BYTES);
    }
    assert(strstr(text, "fellow") != NULL);
    assert(m.peak_bytes <= 6000000);
  }
  fclose(model);
  return 0;
}
