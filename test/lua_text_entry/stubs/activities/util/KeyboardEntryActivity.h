#pragma once
#include "activities/Activity.h"
enum class InputType { Text, Password, Url };
class KeyboardEntryActivity : public Activity {
 public:
  std::string title, value;
  size_t limit;
  InputType mode;
  KeyboardEntryActivity(GfxRenderer&, MappedInputManager&, std::string t, std::string v, size_t l, InputType m)
      : title(t), value(v), limit(l), mode(m) {}
};