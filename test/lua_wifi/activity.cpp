// Production Lua binding/session + entire production Activity adapter.
// VM scripts are non-Notes callers; device/navigation/selector are labelled seams.
#include <GfxRenderer.h>
#include <HalLuaHttp.h>
#include <MappedInputManager.h>
#include <Memory.h>

#include <cassert>
#include <cstring>
#include <iostream>

#include "LuaWifi.h"
extern "C" {
#include <lualib.h>
}
struct Runner {
  inline static Runner* live = nullptr;
  lua_State* L = nullptr;
  std::shared_ptr<ink::WifiConnection> session;
  Runner(GfxRenderer&, MappedInputManager&, const std::string&, const std::string&) { live = this; }
  ~Runner() {
    shutdown();
    live = nullptr;
  }
  void lua(const char* s) {
    int rc = luaL_dostring(L, s);
    if (rc) std::cerr << lua_tostring(L, -1) << '\n';
    assert(!rc);
  }
  bool init() {
    session = std::make_shared<ink::WifiConnection>();
    L = luaL_newstate();
    luaL_openlibs(L);
    lua_newtable(L);
#ifndef WIFI_BASELINE
    ink::registerWifi(L, *session);
#endif
    lua_setglobal(L, "smudge");
    return true;
  }
  std::shared_ptr<ink::WifiConnection> wifiConnection() { return session; }
  void shutdown() {
    if (session) session->cancel();
    session.reset();
    if (L) lua_close(L);
    L = nullptr;
  }
  bool loadScript(const std::string&) { return true; }
  bool networkEnabled() { return false; }
  bool cooperativeBrowser() { return false; }
  bool preventAutoSleep() { return false; }
  bool shouldExit() { return false; }
  bool hasError() { return false; }
  const std::string& getErrorMessage() {
    static std::string s;
    return s;
  }
  void requestNativeCancel() {
    if (session) session->cancel();
  }
  void clearNativeCancel() {}
  void onInit() {}
  void onUpdate() {}
  void onDraw() {}
  void onExit() { requestNativeCancel(); }
  void onButton(const char* b, bool) {
    if (!strcmp(b, "back")) session->cancel();
  }
  void onTap(int, int) {}
  void onTouch(int, int, const char*) {}
  bool hasLongPressHandler() { return false; }
  void onLongPress(int, int) {}
  bool hasActiveTouchHold() { return false; }
  void onTouchRelease() {}
  void onSwipe(const char*) {}
  bool checkAndClearRedrawRequested() { return false; }
  bool checkAndClearFullRefreshRequested() { return false; }
};
#include "LuaAppActivity.h"
using App = LuaAppActivityAdapter<Runner>;
int main() {
  GfxRenderer gfx;
  MappedInputManager input;
  // No manifest network declaration: startup does not invoke the selector.
  {
    App a(gfx, input, "/apps/generic", "Generic Lua app");
    a.onEnter();
    assert(!a.child);
    Runner::live->lua(
        "assert(type(smudge.wifi_connect)=='function');assert(smudge.wifi_connect());local "
        "s,b=smudge.wifi_poll();assert(s=='connecting' and b);assert(not smudge.wifi_connect())");
    a.loop();
    assert(a.child && a.resultCallback);
    auto* selector = dynamic_cast<WifiSelectionActivity*>(a.child.get());
    assert(selector && selector->wanted());
    auto callback = std::move(a.resultCallback);
    a.child.reset();
    wifiUp = true;
    callback({false});
    Runner::live->lua("local s,b=smudge.wifi_poll();assert(s=='connected' and not b)");
    for (int i = 0; i < 4; ++i) a.loop();
    assert(!a.child);
    a.onExit();
    assert(!wifiUp && disconnects == 1);
  }
  // A successful selector transfers its radio even if the link drops before the real parent callback.
  {
    wifiUp = false;
    int before = disconnects;
    App a(gfx, input, "/apps/generic", "Generic Lua app");
    a.onEnter();
    Runner::live->lua("assert(smudge.wifi_connect())");
    a.loop();
    assert(a.child);
    auto callback = std::move(a.resultCallback);
    wifiUp = true;  // Native selector succeeds and leaves its radio enabled for the parent.
    a.child.reset();
    wifiUp = false;  // AP/IP disappears before ActivityManager delivers the successful result.
    callback({false});
    Runner::live->lua("local s,b=smudge.wifi_poll();assert(s=='error' and not b)");
    a.onExit();
    assert(disconnects == before + 1 && "successful selector must retain radio cleanup after link loss");
    std::cout << "PASS successful selector/link-loss production callback retains exit cleanup\n";
  }
  // Borrowed connection: no modal and no radio teardown.
  {
    wifiUp = true;
    int before = disconnects;
    App a(gfx, input, "/apps/other", "Other Lua");
    a.onEnter();
    Runner::live->lua("assert(smudge.wifi_connect());assert(smudge.wifi_poll()=='connected')");
    a.loop();
    assert(!a.child);
    a.onExit();
    assert(wifiUp && disconnects == before);
  }
  // Failure/no-saved-network/timeout selector outcomes are retryable, no auto replay.
  {
    wifiUp = false;
    App a(gfx, input, "/apps/generic", "Generic");
    a.onEnter();
    for (int reason = 0; reason < 3; ++reason) {
      Runner::live->lua("assert(smudge.wifi_connect())");
      a.loop();
      assert(a.child);
      auto cb = std::move(a.resultCallback);
      a.child.reset();
      cb({true});
      Runner::live->lua("local s,b,e=smudge.wifi_poll();assert(s=='error' and not b and e:find('Settings'))");
      a.loop();
      assert(!a.child);
    }
    a.onExit();
  }
  // Cancel, Back, sleep, Home, lock, frontlight and destruction all invalidate callbacks.
  for (int mode = 0; mode < 7; ++mode) {
    wifiUp = false;
    App a(gfx, input, "/apps/generic", "Generic");
    a.onEnter();
    Runner::live->lua("assert(smudge.wifi_connect())");
    a.loop();
    assert(a.child);
    auto session = Runner::live->session;
    auto cb = std::move(a.resultCallback);
    auto* selector = dynamic_cast<WifiSelectionActivity*>(a.child.get());
    assert(selector->wanted());
    if (mode == 0) Runner::live->lua("smudge.wifi_cancel()");
    if (mode == 1) {
      input.back = true;
      a.loop();
      input.back = false;
    }
    if (mode == 2) a.prepareForSleep();
    if (mode == 3) a.handleHomeGesture();
    if (mode == 4) a.onInputLockChanged(true);
    if (mode == 5) a.onFrontlightPanelOpened();
    if (mode == 6) a.onExit();
    assert(!selector->wanted());
    a.child.reset();
    // A malicious/late successful result must not change state or tear down a successor radio.
    wifiUp = true;
    int before = disconnects;
    cb({false});
    assert(!session->ownsWifi());
    assert(!strcmp(session->state(), "cancelled") && wifiUp && disconnects == before);
    if (mode != 6) {
      wifiUp = false;
      Runner::live->lua("assert(smudge.wifi_connect())");
      a.loop();
      assert(a.child);
      cb({false});
      assert(!strcmp(session->state(), "connecting"));
      a.child.reset();
      a.resultCallback = {};
      a.onExit();
    }
  }
  // Policy refusal and modal allocation failure remain retryable and do not acquire radio ownership.
  {
    wifiUp = false;
    networking = false;
    App a(gfx, input, "/apps/generic", "Generic");
    a.onEnter();
    Runner::live->lua(
        "assert(not smudge.wifi_connect());local s,b,e=smudge.wifi_poll();assert(s=='error' and not b and "
        "e:find('Settings'))");
    a.loop();
    assert(!a.child);
    networking = true;
    Runner::live->lua("assert(smudge.wifi_connect());smudge.wifi_cancel()");
    a.loop();
    assert(!a.child);
    Runner::live->lua("assert(smudge.wifi_connect())");
    coordinator::failAllocation<WifiSelectionActivity> = true;
    a.loop();
    coordinator::failAllocation<WifiSelectionActivity> = false;
    assert(!a.child);
    Runner::live->lua("assert(smudge.wifi_poll()=='error')");
    a.onExit();
  }
  // A result callback retained beyond Activity and Runner destruction is harmless.
  std::function<void(const ActivityResult&)> late;
  {
    wifiUp = false;
    App a(gfx, input, "/apps/generic", "Generic");
    a.onEnter();
    Runner::live->lua("assert(smudge.wifi_connect())");
    a.loop();
    late = std::move(a.resultCallback);
    a.child.reset();
    a.onExit();
  }
  wifiUp = true;
  int before = disconnects;
  late({false});
  assert(wifiUp && disconnects == before);
  std::cout
      << "PASS generic Lua wifi binding + production Activity loop/callback/lifecycle: no startup Wi-Fi, borrowed fast "
         "path, retry, cancel/Back/Home/sleep/lock/frontlight, stale callbacks, teardown ownership\n";
}
