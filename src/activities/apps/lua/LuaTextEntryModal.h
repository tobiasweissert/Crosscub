#pragma once
#include "LuaTextEntry.h"
class Activity;
class GfxRenderer;
class MappedInputManager;
namespace ink {
// Main-loop only, after releasing Lua ownership. No Lua calls inside callback.
bool openTextEntryModal(Activity& activity, GfxRenderer& renderer, MappedInputManager& input,
                        const std::shared_ptr<TextEntrySession>& session);
}  // namespace ink