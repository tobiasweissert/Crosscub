#pragma once
inline bool wifiUp = true;
namespace HalLuaHttp {
inline bool wifiConnected() { return wifiUp; }
inline bool networkEnabled() { return true; }
}  // namespace HalLuaHttp
