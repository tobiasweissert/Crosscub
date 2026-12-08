#pragma once
#include "LuaTextEntry.h"
extern "C" {
#include "lauxlib.h"
#include "lua.h"
}
namespace ink {
inline TextEntrySession& textEntrySession(lua_State* L) {
  return *static_cast<TextEntrySession*>(lua_touserdata(L, lua_upvalueindex(1)));
}
inline int textEntryRequest(lua_State* L) {
  // Type/size-check before copying strings: no unbounded native allocation.
  size_t titleSize = 0, valueSize = 0, modeSize = 0;
  const char* title = lua_type(L, 1) == LUA_TSTRING ? lua_tolstring(L, 1, &titleSize) : nullptr;
  const char* value = lua_type(L, 2) == LUA_TSTRING ? lua_tolstring(L, 2, &valueSize) : nullptr;
  const char* mode =
      lua_isnoneornil(L, 4) ? "text" : (lua_type(L, 4) == LUA_TSTRING ? lua_tolstring(L, 4, &modeSize) : nullptr);
  if (lua_isnoneornil(L, 4)) modeSize = 4;
  lua_Integer limit = lua_isinteger(L, 3) ? lua_tointeger(L, 3) : 0;
  uint32_t id = 0;
  if (title && value && mode && titleSize <= 128 && limit >= 1 && limit <= 4096 && valueSize <= size_t(limit) &&
      modeSize <= 8)
    id = textEntrySession(L).request(std::string(title, titleSize), std::string(value, valueSize), size_t(limit),
                                     std::string(mode, modeSize));
  if (id) {
    lua_pushinteger(L, id);
    return 1;
  }
  lua_pushnil(L);
  lua_pushliteral(L, "busy_or_invalid");
  return 2;
}
inline uint32_t textEntryId(lua_State* L) {
  if (!lua_isinteger(L, 1)) return 0;
  auto n = lua_tointeger(L, 1);
  return n > 0 && n <= 0x7fffffff ? uint32_t(n) : 0;
}
inline int textEntryPollResult(lua_State* L) {
  const auto& result = **static_cast<TextEntryResult**>(lua_touserdata(L, 1));
  const char* state = "missing";
  switch (result.status) {
    case TextEntryStatus::Pending:
      state = "pending";
      break;
    case TextEntryStatus::Done:
      state = "done";
      break;
    case TextEntryStatus::Cancelled:
      state = "cancelled";
      break;
    default:
      break;
  }
  lua_pushstring(L, state);
  if (result.status == TextEntryStatus::Done) {
    lua_pushlstring(L, result.value.data(), result.value.size());
    return 2;
  }
  return 1;
}
inline int textEntryPoll(lua_State* L) {
  luaL_checkstack(L, 3, "text entry result");
  const uint32_t id = textEntryId(L);
  TextEntryResult* active = nullptr;
  lua_pushcfunction(L, textEntryPollResult);
  lua_pushlightuserdata(L, &active);
  int status, count;
  {
    auto result = textEntrySession(L).poll(id);
    active = &result;
    count = result.status == TextEntryStatus::Done ? 2 : 1;
    status = lua_pcall(L, 1, count, 0);
  }
  // Lua OOM must not longjmp past the native result's string destructor.
  if (status != LUA_OK) return lua_error(L);
  return count;
}
inline int textEntryCancel(lua_State* L) {
  lua_pushboolean(L, textEntrySession(L).cancel(textEntryId(L)));
  return 1;
}
inline void registerTextEntryApi(lua_State* L, TextEntrySession& session) {
  const struct {
    const char* name;
    lua_CFunction function;
  } bindings[] = {{"text_entry_request", textEntryRequest},
                  {"text_entry_poll", textEntryPoll},
                  {"text_entry_cancel", textEntryCancel}};
  for (const auto& binding : bindings) {
    lua_pushlightuserdata(L, &session);
    lua_pushcclosure(L, binding.function, 1);
    lua_setfield(L, -2, binding.name);
  }
}
}  // namespace ink