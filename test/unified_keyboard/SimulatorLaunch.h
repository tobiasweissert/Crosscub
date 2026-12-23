#pragma once
#if defined(SIMULATOR)
#include <cstdlib>
#include <cstring>

#include "activities/apps/lua/LuaAppActivity.h"
#include "activities/reader/EpubReaderPercentSelectionActivity.h"
#include "activities/settings/FrontlightTimePickerActivity.h"
#include "activities/util/KeyboardEntryActivity.h"

// Opt-in capture entrypoints use the real activity manager, renderer and inputs.
// No hardware path, real credentials, transport operations or fake screenshots.
inline void crosscubKeyboardQaLaunch(GfxRenderer& renderer, MappedInputManager& input, ActivityManager& manager) {
  static bool checked = false;
  if (checked) return;
  checked = true;
  const char* which = std::getenv("CROSSCUB_SIM_KEYBOARD_CASE");
  if (!which || !*which) return;
  const char* orientation = std::getenv("CROSSCUB_SIM_ORIENTATION");
  renderer.setOrientation(orientation && std::strcmp(orientation, "landscape") == 0 ? GfxRenderer::LandscapeClockwise
                                                                                    : GfxRenderer::Portrait);
  if (std::strcmp(which, "percent") == 0) {
    manager.replaceActivity(std::make_unique<EpubReaderPercentSelectionActivity>(renderer, input, 42.0f));
  } else if (std::strcmp(which, "page") == 0) {
    manager.replaceActivity(
        std::make_unique<EpubReaderPercentSelectionActivity>(renderer, input, uint32_t{42}, uint32_t{500}));
  } else if (std::strcmp(which, "time") == 0) {
    manager.replaceActivity(std::make_unique<FrontlightTimePickerActivity>(renderer, input, StrId::STR_SETTINGS, 570));
  } else if (std::strncmp(which, "app:", 4) == 0) {
    const char* id = which + 4;
    for (const char* allowed :
         {"browser", "flashcards", "habits", "pomodoro", "weather", "wordle", "sudoku", "cp-calculator"}) {
      if (std::strcmp(id, allowed) != 0) continue;
      manager.replaceActivity(std::make_unique<LuaAppActivity>(renderer, input, std::string("/apps/") + id, id));
      return;
    }
  } else {
    const bool password = std::strcmp(which, "password") == 0;
    const bool url = std::strcmp(which, "url") == 0;
    const char* initial = url ? "https://example.org/" : password ? "test-only" : "Keyboard consistency";
    if (std::strcmp(which, "long-text") == 0)
      initial =
          "Long editable text with UTF-8: Zürich. The cursor must remain visible in both orientations, even when the "
          "value wraps across multiple lines. This is synthetic emulator test data, not a private note.";
    manager.replaceActivity(std::make_unique<KeyboardEntryActivity>(renderer, input, "Keyboard QA", initial, 2048,
                                                                    password ? InputType::Password
                                                                    : url    ? InputType::Url
                                                                             : InputType::Text));
  }
}
#endif
