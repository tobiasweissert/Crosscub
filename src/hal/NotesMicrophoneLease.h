#pragma once
#include <atomic>

namespace notes::microphone {
// Shared by both workers; failed checked teardown keeps admission closed until reboot.
inline std::atomic<bool> owned{false};
inline bool acquire() {
  bool available = false;
  return owned.compare_exchange_strong(available, true);
}
inline void release(bool healthy) {
  if (healthy) owned.store(false);
}
}  // namespace notes::microphone
