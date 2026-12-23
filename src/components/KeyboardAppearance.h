#pragma once

#include <FreeInkUI.h>
#include <algorithm>

class GfxRenderer;

// One keycap treatment for text, numeric entry and app-owned game pads.
// Layout, allowed characters, interaction ownership and value parsing stay local.
namespace keyboard_appearance {
constexpr uint8_t KEY_RADIUS = 3;

inline void apply(freeink::ui::KeyboardProps& props, int16_t gap) {
  props.keyStyles = freeink::ui::defaultKeyStyles();
  props.keyRadius = KEY_RADIUS;
  props.gap = std::max<int16_t>(0, gap);
  props.rowGap = props.gap;
  props.labelText.font = freeink::ui::FONT_SLOT_BODY;
  props.background = freeink::ui::Paint::dither(freeink::ui::Color::LightGray);
}

inline void apply(freeink::ui::KeyGridProps& props, int16_t gap) {
  props.keyStyles = freeink::ui::defaultKeyStyles();
  props.radius = KEY_RADIUS;
  props.gap = std::max<int16_t>(0, gap);
  props.labelText.font = freeink::ui::FONT_SLOT_BODY;
  props.labelText.align = freeink::ui::TextAlign::Center;
}

template <size_t MaxInteractions>
void grid(freeink::ui::Frame<MaxInteractions>& frame, freeink::ui::Rect rect,
          freeink::ui::KeyGridProps props, int16_t gap) {
  apply(props, gap);
  frame.target().fill(rect, freeink::ui::Paint::dither(freeink::ui::Color::LightGray));
  freeink::ui::keyGrid(frame, rect, props);
}

// Lua pads retain their exact painted/tappable rectangles and gameplay state.
// tone: 0 normal, 1 light gray, 2 dark/black. No hit targets are registered here.
void drawKeycap(GfxRenderer& renderer, int x, int y, int w, int h, const char* label,
                bool selected, int tone);
}  // namespace keyboard_appearance