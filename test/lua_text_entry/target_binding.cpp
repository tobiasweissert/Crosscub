#include <type_traits>

#include "LuaTextEntryBinding.h"
static_assert(std::is_same_v<decltype(&ink::textEntryRequest), lua_CFunction>);
static_assert(std::is_same_v<decltype(&ink::textEntryPoll), lua_CFunction>);
static_assert(std::is_same_v<decltype(&ink::textEntryCancel), lua_CFunction>);
void compile_binding(lua_State* state, ink::TextEntrySession& session) { ink::registerTextEntryApi(state, session); }
