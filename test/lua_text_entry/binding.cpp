#include <cassert>
#include <iostream>

#include "src/activities/apps/lua/LuaTextEntryBinding.h"
extern "C" {
#include "lualib.h"
}
int main() {
  lua_State* L = luaL_newstate();
  luaL_openlibs(L);
  ink::TextEntrySession s;
  lua_newtable(L);
  ink::registerTextEntryApi(L, s);
  lua_setglobal(L, "smudge");
  auto run = [&](const char* code) {
    if (luaL_dostring(L, code) != LUA_OK) {
      std::cerr << lua_tostring(L, -1) << '\n';
      assert(false);
    }
  };
  run("id=assert(smudge.text_entry_request('Title','é',2,'text')); assert(smudge.text_entry_poll(id)=='pending'); "
      "local id2,err=smudge.text_entry_request('Other','',8,'text'); assert(id2==nil and err=='busy_or_invalid')");
  ink::TextEntryRequest r;
  assert(s.take(r));
  assert(r.value == "é" && r.limit == 2);
  s.complete(r.id, false, "ö");
  run("local state,value=smudge.text_entry_poll(id); assert(state=='done' and value=='ö'); "
      "assert(smudge.text_entry_poll(id)=='missing'); assert(smudge.text_entry_request('Bad','é',1,'text')==nil); "
      "assert(smudge.text_entry_request('Bad','',1.5,'text')==nil); "
      "assert(smudge.text_entry_request({},'',2,'text')==nil); "
      "assert(smudge.text_entry_request('Bad','',900000,'text')==nil); "
      "assert(smudge.text_entry_request('Bad','a'..string.char(0),8,'text')==nil); "
      "id=assert(smudge.text_entry_request('Cancel','',8,'url')); assert(smudge.text_entry_cancel(id)); "
      "assert(smudge.text_entry_poll(id)=='cancelled')");
  s.invalidate();
  run("assert(smudge.text_entry_request('Dead','',8,'text')==nil)");
  lua_close(L);
  std::cout << "Lua native binding: request/poll/cancel and validation passed\n";
}