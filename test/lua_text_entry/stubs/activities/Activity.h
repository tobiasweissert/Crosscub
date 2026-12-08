#pragma once
#include <functional>
#include <memory>
#include <string>
#include <variant>
struct KeyboardResult {
  std::string text;
};
struct ActivityResult {
  bool isCancelled = false;
  std::variant<std::monostate, KeyboardResult> data;
};
class GfxRenderer {};
class MappedInputManager {};
class Activity {
 public:
  virtual ~Activity() = default;
  void requestUpdate() {}
  std::unique_ptr<Activity> child;
  std::function<void(const ActivityResult&)> callback;
  void startActivityForResult(std::unique_ptr<Activity>&& c, std::function<void(const ActivityResult&)> f) {
    child = std::move(c);
    callback = std::move(f);
  }
};