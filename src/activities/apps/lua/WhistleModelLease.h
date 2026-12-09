#pragma once
#include <atomic>

namespace ink::whistleModel {
// Serializes model readers/installers only; never powers or leases the microphone.
inline std::atomic<bool> held{false};
inline bool acquire() {
  bool expected = false;
  return held.compare_exchange_strong(expected, true);
}
inline void release() { held.store(false, std::memory_order_release); }
}  // namespace ink::whistleModel
