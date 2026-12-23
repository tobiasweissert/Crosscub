#pragma once
inline bool wifiUp = false, networking = true;
inline int disconnects = 0;
namespace HalLuaHttp {
inline bool wifiConnected() { return wifiUp; }
inline bool networkEnabled() { return networking; }
inline void disconnectWifi() {
  wifiUp = false;
  ++disconnects;
}
}  // namespace HalLuaHttp
