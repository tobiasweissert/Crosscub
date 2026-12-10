#pragma once
#ifndef SIMULATOR
#error "Simulator compatibility headers must never enter a firmware build"
#endif
// Reuse the real application policy; its BoardConfig capability guards make
// this a no-op on the non-haptic simulated Sticky. Do not shadow other HALs.
#include "../../../lib/hal/HalHaptics.h"
