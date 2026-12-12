#pragma once
#include <freertos/task.h>

inline int xTaskCreateWithCaps(void (*fn)(void*), const char* name, unsigned stack, void* arg,
                               unsigned priority, void* handle, unsigned) {
  return xTaskCreate(fn, name, stack, arg, priority, handle);
}
inline void vTaskDeleteWithCaps(void* handle) { vTaskDelete(handle); }
