#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "src/activities/apps/lua/LuaRuntime.h"
#include "src/activities/apps/lua/LuaTextEntryBinding.h"
static size_t used = 0, peak = 0;
static void* alloc(void*, void* p, size_t old, size_t n) {
  if (!p) old = 0;
  if (!n) {
    free(p);
    used -= old;
    return nullptr;
  }
  if (n > 2097152 - (used - old)) return nullptr;
  void* q = realloc(p, n);
  if (q) {
    used = used - old + n;
    if (used > peak) peak = used;
  }
  return q;
}
static int asset(lua_State* L) {
  FILE* f = fopen(luaL_checkstring(L, 1), "rb");
  if (!f) {
    lua_pushnil(L);
    return 1;
  }
  size_t cap = luaL_checkinteger(L, 2);
  luaL_Buffer b;
  char* p = luaL_buffinitsize(L, &b, cap);
  size_t n = fread(p, 1, cap, f);
  fclose(f);
  luaL_pushresultsize(&b, n);
  return 1;
}
int main() {
  auto* L = lua_newstate(alloc, nullptr);
  assert(L);
  assert(ink::runtime::openEssential(L) == LUA_OK);
  lua_pushcfunction(L, asset);
  lua_setglobal(L, "read_asset");
  auto run = [&](const char* code) {
    int rc = luaL_dostring(L, code);
    if (rc) fprintf(stderr, "%s\n", lua_tostring(L, -1));
    assert(!rc);
  };
  run(R"(
 files={['note1.md']='Imported original.'}; writes=0
 smudge={get_device=function()return 'sticky'end,get_bounds=function()return 480,800 end,
 get_memory=function()return {lua_max_kb=2048}end,get_orientation=function()return 0 end,
 set_orientation=function()end,request_update=function()end,clear=function()end,rect=function()end,
 rounded_rect=function()end,bitmap=function()end,log=function()end,
 file_exists=function(p)return files[p]~=nil end,
 read_file=function(p,n)if p:match('^art/')then return read_asset(p,n)end;return files[p]and files[p]:sub(1,n)end,
 write_file=function(p,s)files[p]=s;writes=writes+1;return true end}
 )");
  ink::TextEntrySession session;
  lua_getglobal(L, "smudge");
  ink::registerTextEntryApi(L, session);
  lua_pop(L, 1);
  run("a=dofile('main.lua');on_init();on_draw();on_button('up',true);on_draw();on_button('confirm',true);assert(select("
      "3,a.state())=='create');on_button('confirm',true);assert(writes==0)");
  ink::TextEntryRequest request;
  assert(session.take(request));
  assert(request.title == "New note" && request.limit == 3072 && request.mode == "text" && request.value.empty());
  assert(session.complete(request.id, false, "Keyboard Grüße."));
  run("on_update();assert(select(3,a.state())=='create_review');on_draw();on_button('confirm',true);assert(select(3,a."
      "state())=='note' and select(4,a.state())==2);assert(select(1,a.state())=='Keyboard "
      "Grüße.');on_exit();assert(writes==1 and files['note1.md']=='Imported original.')");
  // New VM-controller callbacks, releasing retained font graphs before reopening.
  run("a=nil;on_init=nil;on_draw=nil;on_button=nil;on_update=nil;on_touch=nil;on_exit=nil;on_swipe=nil;collectgarbage('"
      "collect');a=dofile('main.lua');on_init();on_button('down',true);on_button('confirm',true);assert(select(1,a."
      "state())=='Keyboard Grüße.');on_exit()");
  lua_close(L);
  assert(!used);
  printf("PASS Notes actual native request/complete/poll -> review -> NEW journal -> reload; peak=%zu/2097152\n", peak);
}
