#pragma once
#include "LuaTextEntry.h"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}
namespace ink {
inline TextEntrySession& textEntrySession(lua_State* L) {
  return *static_cast<TextEntrySession*>(lua_touserdata(L,lua_upvalueindex(1)));
}
inline int textEntryRequest(lua_State* L) {
  // Type/size-check before copying strings: no unbounded native allocation.
  size_t titleSize=0, valueSize=0, modeSize=0;
  const char* title=lua_type(L,1)==LUA_TSTRING?lua_tolstring(L,1,&titleSize):nullptr;
  const char* value=lua_type(L,2)==LUA_TSTRING?lua_tolstring(L,2,&valueSize):nullptr;
  const char* mode=lua_isnoneornil(L,4)?"text":
      (lua_type(L,4)==LUA_TSTRING?lua_tolstring(L,4,&modeSize):nullptr);
  if (lua_isnoneornil(L,4)) modeSize=4;
  lua_Integer limit=lua_isinteger(L,3)?lua_tointeger(L,3):0;
  uint32_t id=0;
  if (title && value && mode && titleSize<=128 && limit>=1 && limit<=4096 && valueSize<=size_t(limit) && modeSize<=8)
    id=textEntrySession(L).request(std::string(title,titleSize),std::string(value,valueSize),size_t(limit),std::string(mode,modeSize));
  if (id) { lua_pushinteger(L,id); return 1; }
  lua_pushnil(L); lua_pushliteral(L,"busy_or_invalid"); return 2;
}
inline uint32_t textEntryId(lua_State* L) {
  if (!lua_isinteger(L,1)) return 0;
  auto n=lua_tointeger(L,1); return n>0 && n<=0x7fffffff?uint32_t(n):0;
}
inline int textEntryPoll(lua_State* L) {
  auto result=textEntrySession(L).poll(textEntryId(L));
  const char* state="missing";
  switch(result.status) {
    case TextEntryStatus::Pending: state="pending"; break;
    case TextEntryStatus::Done: state="done"; break;
    case TextEntryStatus::Cancelled: state="cancelled"; break;
    default: break;
  }
  lua_pushstring(L,state);
  if (result.status==TextEntryStatus::Done) { lua_pushlstring(L,result.value.data(),result.value.size()); return 2; }
  return 1;
}
inline int textEntryCancel(lua_State* L) {
  lua_pushboolean(L,textEntrySession(L).cancel(textEntryId(L))); return 1;
}
inline void registerTextEntryApi(lua_State* L,TextEntrySession& session) {
  for (const auto& binding : {std::pair{"text_entry_request",textEntryRequest},
      std::pair{"text_entry_poll",textEntryPoll},std::pair{"text_entry_cancel",textEntryCancel}}) {
    lua_pushlightuserdata(L,&session); lua_pushcclosure(L,binding.second,1); lua_setfield(L,-2,binding.first);
  }
}
} // namespace ink