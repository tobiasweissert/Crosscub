#pragma once
#include "WhistleModelDownload.h"
extern "C" {
#include <lauxlib.h>
#include <lua.h>
}
namespace ink {
inline WhistleModelDownload& modelOwner(lua_State* L) {
  return *static_cast<WhistleModelDownload*>(lua_touserdata(L, lua_upvalueindex(1)));
}
inline void registerWhistleModel(lua_State* L, WhistleModelDownload& owner) {
  if (!WhistleModelDownload::supported()) return;
  struct Binding {
    const char* name;
    lua_CFunction fn;
  };
  const Binding bindings[] = {{"whistle_model_check",
                               [](lua_State* L) {
                                 lua_pushboolean(L, modelOwner(L).start(false));
                                 return 1;
                               }},
                              {"whistle_model_download",
                               [](lua_State* L) {
                                 lua_pushboolean(L, modelOwner(L).start(true));
                                 return 1;
                               }},
                              {"whistle_model_cancel",
                               [](lua_State* L) {
                                 modelOwner(L).cancel();
                                 return 0;
                               }},
                              {"whistle_model_poll", [](lua_State* L) {
                                 auto& m = modelOwner(L);
                                 lua_pushstring(L, m.state());
                                 lua_pushinteger(L, m.downloaded());
                                 lua_pushinteger(L, WhistleModelDownload::bytes);
                                 lua_pushstring(L, m.error());
                                 lua_pushboolean(L, m.busy());
                                 return 5;
                               }}};
  for (const auto& binding : bindings) {
    lua_pushlightuserdata(L, &owner);
    lua_pushcclosure(L, binding.fn, 1);
    lua_setfield(L, -2, binding.name);
  }
}
}  // namespace ink
