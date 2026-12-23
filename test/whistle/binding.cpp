#include <cassert>
#include <cstdio>
#include <string>

#include "Dictation.h"
#include "LuaTextEntryBinding.h"
#include "LuaWifi.h"
#include "TestPlatform.h"
#include "WhistleOffline.h"
extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
namespace ink {
class LuaRunner {
 public:
  std::string appId_ = "cp-notes";
  Dictation dictation_;
  struct {
    bool active = false;
    struct Snapshot {
      bool busy;
    };
    Snapshot snapshot() const { return {active}; }
    bool start() {
      active = true;
      return true;
    }
  } liveDictation_;
  std::shared_ptr<TextEntrySession> textEntry_ = std::make_shared<TextEntrySession>();
  std::shared_ptr<WifiConnection> wifiConnection_ = std::make_shared<WifiConnection>();
  static int l_dictationStart(lua_State*);
  static int l_dictationStop(lua_State*);
  static int l_dictationPoll(lua_State*);
  static int l_dictationCancel(lua_State*);
  void registerSmudgeApi();
  lua_State* L = nullptr;
};
static LuaRunner* s_activeRunner = nullptr;
#include "binding-exact.inc"
}  // namespace ink
extern "C" int whistle_offline_session(WhistleRead, WhistleCancel, void*, const float*, size_t, int, char*, size_t,
                                       WhistleMetrics*, const WhistleModelDirectory*) {
  return WHISTLE_AUDIO;
}
int main() {
  ink::LuaRunner r;
  r.L = luaL_newstate();
  assert(r.L);
  ink::s_activeRunner = &r;
  r.registerSmudgeApi();
  lua_setglobal(r.L, "smudge");
  auto run = [&](const char* s) {
    int rc = luaL_dostring(r.L, s);
    if (rc) std::fprintf(stderr, "%s\n", lua_tostring(r.L, -1));
    assert(rc == 0);
  };
  // Base library only, as production, for asserts and function type checks.
  luaL_requiref(r.L, "_G", luaopen_base, 1);
  lua_pop(r.L, 1);
  r.appId_ = "browser";
  run("local ok,err=smudge.dictation_start('en');assert(ok==nil and type(err)=='string')");
  assert(!queued);
  r.appId_ = "cp-notes";
  r.liveDictation_.active = true;
  run("assert(not smudge.dictation_start('en'))");
  assert(!queued);
  r.liveDictation_.active = false;
  run("local ok,err=smudge.dictation_start('xx');assert(ok==nil and type(err)=='string')");
  assert(!queued);
  run("assert(smudge.dictation_start('de'));local state,text=smudge.dictation_poll();assert(state=='loading' and "
      "text=='');local ok=smudge.dictation_start('en');assert(ok==nil)");
  assert(queued && micBegins == 0);
  run("assert(not smudge.notes_dictation_start())");
  assert(!r.liveDictation_.active);
  run("smudge.dictation_cancel();local state,text=smudge.dictation_poll();assert(state=='cancelling' and text=='')");
  vTaskDelay(0);
  assert(micBegins == 0);
  run("local state,text=smudge.dictation_poll();assert(state=='cancelled' and "
      "text=='');assert(smudge.dictation_start('en'));smudge.dictation_stop()");
  vTaskDelay(0);
  assert(micBegins == 0);
  lua_close(r.L);
  ink::s_activeRunner = nullptr;
  puts("Exact production Lua start/stop/poll/cancel + app admission: PASS");
}
