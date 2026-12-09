#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace ink {
class WhistleModelDownload {
 public:
  ~WhistleModelDownload() { close(); }
  // false verifies/reconciles SD only; true explicitly permits the pinned download.
  bool start(bool download);
  void cancel() { cancelled_.store(true); }
  void close();
  bool busy() const { return !done_.load(std::memory_order_acquire); }
  const char* state() const;
  const char* error() const { return busy() ? "" : error_; }
  size_t downloaded() const { return downloaded_.load(); }
  static constexpr size_t bytes = 14515887;
  static bool supported();

 private:
  std::atomic<bool> done_{true}, cancelled_{false};
  std::atomic<int> phase_{0};
  std::atomic<size_t> downloaded_{0};
  char error_[120] = {};
  bool download_ = false;
  uint32_t deadline_ = 0;
  bool interrupted() const;
  bool verify(const char* path);
  void run();
  static void worker(void*);
};
}  // namespace ink
