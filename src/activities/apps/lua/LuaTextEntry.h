#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace ink {
enum class TextEntryStatus { Missing, Pending, Done, Cancelled };
struct TextEntryRequest {
  uint32_t id = 0;
  std::string title, value, mode;
  size_t limit = 0;
};
struct TextEntryResult {
  TextEntryStatus status = TextEntryStatus::Missing;
  std::string value;
};
// Per-VM mailbox. Native callbacks only publish here, never touch a Lua VM or
// capture an Activity. shutdown invalidates even a callback retaining the box.
class TextEntrySession {
 public:
  static bool validText(const char* s, size_t n) {
    for (size_t i = 0; i < n;) {
      unsigned char c = s[i++];
      if (!c) return false;
      if (c < 128) continue;
      unsigned count;
      uint32_t cp, min;
      if (c >= 0xc2 && c <= 0xdf) {
        count = 1;
        cp = c & 31;
        min = 128;
      } else if (c >= 0xe0 && c <= 0xef) {
        count = 2;
        cp = c & 15;
        min = 2048;
      } else if (c >= 0xf0 && c <= 0xf4) {
        count = 3;
        cp = c & 7;
        min = 65536;
      } else
        return false;
      if (i + count > n) return false;
      while (count--) {
        unsigned char b = s[i++];
        if ((b & 0xc0) != 0x80) return false;
        cp = (cp << 6) | (b & 63);
      }
      if (cp < min || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return false;
    }
    return true;
  }
  uint32_t request(const std::string& title, const std::string& value, size_t limit, const std::string& mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!alive_ || request_.id || !limit || limit > 4096 || title.size() > 128 || value.size() > limit ||
        (mode != "text" && mode != "url" && mode != "password") || !validText(title.data(), title.size()) ||
        !validText(value.data(), value.size()) || next_ == 0x7fffffff)
      return 0;
    request_ = {++next_, title, value, mode, limit};
    status_ = TextEntryStatus::Pending;
    taken_ = false;
    return request_.id;
  }
  bool take(TextEntryRequest& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!alive_ || !request_.id || taken_ || status_ != TextEntryStatus::Pending) return false;
    out = request_;
    taken_ = true;
    return true;
  }
  bool complete(uint32_t id, bool cancelled, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!alive_ || !id || id != request_.id || status_ != TextEntryStatus::Pending) return false;
    if (cancelled || value.size() > request_.limit || !validText(value.data(), value.size())) {
      status_ = TextEntryStatus::Cancelled;
      result_.clear();
    } else {
      status_ = TextEntryStatus::Done;
      result_ = value;
    }
    return true;
  }
  bool cancel(uint32_t id) { return complete(id, true, {}); }
  TextEntryResult poll(uint32_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!alive_ || !id || id != request_.id) return {};
    TextEntryResult out{status_, result_};
    if (status_ != TextEntryStatus::Pending) {
      request_ = {};
      result_.clear();
      status_ = TextEntryStatus::Missing;
    }
    return out;
  }
  void invalidate() {
    std::lock_guard<std::mutex> lock(mutex_);
    alive_ = false;
    request_ = {};
    result_.clear();
    status_ = TextEntryStatus::Missing;
  }

 private:
  std::mutex mutex_;
  bool alive_ = true, taken_ = false;
  uint32_t next_ = 0;
  TextEntryRequest request_;
  TextEntryStatus status_ = TextEntryStatus::Missing;
  std::string result_;
};
}  // namespace ink