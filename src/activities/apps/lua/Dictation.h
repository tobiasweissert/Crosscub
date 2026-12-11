#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace ink {
class Dictation {
 public:
  ~Dictation() { close(); }
  bool start(int language);
  void stop() { stopped_.store(true); }
  void cancel() {
    cancelled_.store(true);
    stopped_.store(true);
  }
  void close();
  bool busy() const { return !done_.load(std::memory_order_acquire); }
  const char* state() const;
  const char* text() const { return !busy() && !cancelled_.load() ? text_ : ""; }
  const char* error() const { return !busy() && !cancelled_.load() ? error_ : ""; }
  // Last start() rejection reason (valid while not running; empty otherwise).
  const char* rejection() const { return rejection_; }
  static bool supported();

 private:
  std::atomic<bool> done_{true}, stopped_{false}, cancelled_{false};
  std::atomic<int> phase_{0};
  int language_ = 0;
  uint32_t deadline_ = 0;
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
  char text_[3073] = {}, error_[80] = {}, rejection_[80] = {};
#else
  char text_[1] = {}, error_[1] = {}, rejection_[1] = {};
#endif
  static void worker(void*);
  static int readModel(void*, size_t, void*, size_t);
  static int checkCancel(void*);
  void run();
};
}  // namespace ink
