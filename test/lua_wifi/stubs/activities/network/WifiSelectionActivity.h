#pragma once
#include "activities/Activity.h"
class WifiSelectionActivity : public Activity {
 public:
  std::function<bool()> wanted;
  WifiSelectionActivity(GfxRenderer& r, MappedInputManager& i, bool = true, bool = false, std::function<bool()> w = {})
      : Activity("Wi-Fi", r, i), wanted(std::move(w)) {}
};
