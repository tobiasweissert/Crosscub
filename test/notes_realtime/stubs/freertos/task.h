#pragma once
#include <atomic>
#include <cstring>
#include <thread>

#include "FreeRTOS.h"
inline std::atomic<bool> holdTasks{false};
inline const char* failTaskName = "";
inline int xTaskCreate(void (*fn)(void*), const char* name, unsigned, void* arg, unsigned, void*) {
  if (!strcmp(name, failTaskName)) return 0;
  std::thread([fn, arg] {
    while (holdTasks.load()) std::this_thread::yield();
    fn(arg);
  }).detach();
  return pdPASS;
}
inline void vTaskDelete(void*) {}
inline void vTaskDelay(unsigned n) { delay(n); }
#define pdMS_TO_TICKS(n) (n)
