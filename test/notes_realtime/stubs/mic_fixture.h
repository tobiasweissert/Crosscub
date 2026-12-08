#pragma once
#include "driver/gpio.h"
#include "driver/i2s_pdm.h"
inline void resetMic() {
  rail = false;
  railPowerUps = 0;
  creates = deletes = disables = sampleRate = 0;
  clk = data = 0;
  initError = disableError = deleteError = createError = enableError = false;
  duringCreate = {};
  activeMic = nullptr;
}
