#pragma once
#include "TestPlatform.h"
inline int xTaskCreateWithCaps(void (*f)(void*), const char*, unsigned stackBytes, void* arg, int, void*,
                               unsigned caps) {
  workerStackBytes = stackBytes;
  workerStackCaps = caps;
  if (taskFail) return 0;
  queued = f;
  queuedArg = arg;
  return 1;
}
