#include <cassert>
#include <cstdio>

#include "Dictation.h"
#include "TestPlatform.h"
#include "WhistleModelLease.h"
#include "WhistleOffline.h"
// Lifecycle fixture only: hardware, SHA and inference are controlled here.
// Real model inference and checksum rejection run independently in host.c.
extern "C" int whistle_offline(WhistleRead, WhistleCancel cancel, void* ctx, const float*, size_t n, int lang,
                               char* out, size_t, WhistleMetrics*) {
  assert(n >= 4000 && n <= 64000);
  assert(lang == 0 || lang == 1);
  assert(!powered);
  if (cancel(ctx)) return WHISTLE_CANCELLED;
  if (!inferenceResult) std::strcpy(out, "fixture transcript, not an inference result");
  return inferenceResult;
}
static ink::Dictation* owner;
int main() {
  ink::Dictation d;
  assert(d.supported());
  assert(!d.start(9));
  assert(ink::whistleModel::acquire());
  assert(!d.start(0) && micBegins == 0 && !powered);
  ink::whistleModel::release();
  assert(d.start(0));
  assert(d.busy());
  assert(micBegins == 0);
  assert(!d.start(0));
  // Xtensa static nested encoder/decoder frames already exceed 24 KiB.
  assert(workerStackBytes >= 65536);
  // The stack must come from PSRAM so Wi-Fi + model download cannot fragment internal RAM.
  assert(workerStackCaps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  d.cancel();
  vTaskDelay(0);
  assert(!d.busy());
  // WithCaps creation must be paired with WithCaps deletion, not plain vTaskDelete.
  assert(withCapsDeletes >= 1);
  assert(micBegins == 0);
  assert(!*d.text());
  missing = true;
  assert(d.start(0));
  vTaskDelay(0);
  assert(!*d.text() && *d.error());
  assert(micBegins == 0);
  missing = false;
  hashFail = true;
  assert(d.start(0));
  vTaskDelay(0);
  assert(!*d.text() && *d.error());
  assert(micBegins == 0);
  hashFail = false;
  taskFail = true;
  assert(!d.start(0));
  assert(!d.busy());
  taskFail = false;
  allocFail = true;
  assert(d.start(0));
  vTaskDelay(0);
  assert(!*d.text() && *d.error());
  assert(!powered);
  allocFail = false;
  owner = &d;
  unsigned before = micBegins;
  onAlloc = []() {
    owner->cancel();
    onAlloc = nullptr;
  };
  assert(d.start(0));
  vTaskDelay(0);
  assert(micBegins == before);
  assert(!powered);
  micFail = true;
  assert(d.start(0));
  vTaskDelay(0);
  assert(!*d.text() && *d.error());
  assert(!powered);
  micFail = false;
  assert(d.start(1));
  vTaskDelay(0);
  assert(!d.busy());
  assert(!std::strcmp(d.state(), "ready"));
  assert(*d.text());
  assert(!powered);
  d.cancel();
  assert(!*d.text());
  assert(!std::strcmp(d.state(), "cancelled"));
  inferenceResult = WHISTLE_MEMORY;
  assert(d.start(0));
  vTaskDelay(0);
  assert(!*d.text() && *d.error());
  assert(!powered);
  inferenceResult = 0;
  assert(d.start(0));
  d.stop();
  vTaskDelay(0);
  assert(!*d.text());
  assert(!powered);
  assert(d.start(0));
  clockMs += 120001;
  vTaskDelay(0);
  assert(!*d.text());
  assert(!powered);
  assert(d.start(0));
  d.close();
  assert(!d.busy());
  assert(!powered);
  assert(!*d.text());
  printf("Actual Dictation worker lifecycle fixture: PASS (mic starts=%d ends=%d)\n", micBegins, micEnds);
}
