#pragma once
#include <HalLuaHttp.h>

#include <cstdint>
#include <cstring>
#include <mutex>
extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace ink {
// Activity-thread modal handoff; credentials never cross the Lua boundary.
class WifiConnection {
 public:
  bool connect() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_) return false;
    if (!HalLuaHttp::networkEnabled()) {
      state_ = "error";
      return false;
    }
    if (HalLuaHttp::wifiConnected()) {
      state_ = "connected";
      return true;
    }
    if (!++generation_) ++generation_;
    pending_ = generation_;
    state_ = "connecting";
    return true;
  }
  uint32_t takeRequest() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!pending_ || opened_ == pending_) return 0;
    opened_ = pending_;
    return pending_;
  }
  bool wanted(uint32_t id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return id && pending_ == id;
  }
  void complete(uint32_t id, bool transferredWifi, bool connected) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!id || pending_ != id) return;
    pending_ = 0;
    // A successful selector hands off its radio even if the link has already dropped.
    owned_ = owned_ || transferredWifi;
    state_ = transferredWifi && connected ? "connected" : "error";
  }
  void cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_ = 0;
    state_ = "cancelled";
  }
  const char* state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
  }
  bool ownsWifi() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return owned_;
  }

 private:
  mutable std::mutex mutex_;
  uint32_t generation_ = 0, pending_ = 0, opened_ = 0;
  bool owned_ = false;
  const char* state_ = "idle";
};
inline WifiConnection& wifiOwner(lua_State* L) {
  return *static_cast<WifiConnection*>(lua_touserdata(L, lua_upvalueindex(1)));
}
inline void registerWifi(lua_State* L, WifiConnection& owner) {
  const struct {
    const char* name;
    lua_CFunction fn;
  } bindings[] = {{"wifi_connect",
                   [](lua_State* L) {
                     lua_pushboolean(L, wifiOwner(L).connect());
                     return 1;
                   }},
                  {"wifi_cancel",
                   [](lua_State* L) {
                     wifiOwner(L).cancel();
                     return 0;
                   }},
                  {"wifi_poll", [](lua_State* L) {
                     const char* state = wifiOwner(L).state();
                     lua_pushstring(L, state);
                     lua_pushboolean(L, !strcmp(state, "connecting"));
                     lua_pushstring(
                         L, !strcmp(state, "error")
                                ? "Wi-Fi unavailable. Check networking and saved networks in Settings, then retry."
                                : "");
                     return 3;
                   }}};
  for (const auto& binding : bindings) {
    lua_pushlightuserdata(L, &owner);
    lua_pushcclosure(L, binding.fn, 1);
    lua_setfield(L, -2, binding.name);
  }
}
}  // namespace ink
