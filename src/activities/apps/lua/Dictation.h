#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace ink {
class Dictation {
 public:
  ~Dictation() { close(); }
  bool start(int language, bool stream = false);
  const char* chunk() const { return pending_.load() ? text_ : ""; }
  bool missedAudio() const { return missed_.load(); }
  void acknowledge() { pending_.store(false); }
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
  // Last synchronous start() refusal; persists once a start is accepted.
  const char* rejection() const { return rejection_; }
  static bool supported();

 private:
  std::atomic<bool> done_{true}, stopped_{false}, cancelled_{false};
  std::atomic<int> phase_{0};
  std::atomic<bool> pending_{false}, missed_{false};
  bool streaming_ = false;
  int language_ = 0;
  uint32_t deadline_ = 0;
#if defined(CROSSCUB_WHISTLE) && !defined(SIMULATOR)
  char text_[3073] = {}, error_[80] = {}, rejection_[80] = {};
#else
  char text_[1] = {}, error_[1] = {}, rejection_[1] = {};
#endif
  struct Capture;
  static void capture(void*);
  const char* stream(void*, float*, bool&);
  static void worker(void*);
  static int readModel(void*, size_t, void*, size_t);
  static int checkCancel(void*);
  void run();
};
}  // namespace ink
