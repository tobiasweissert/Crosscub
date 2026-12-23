#pragma once
inline bool networkAllowed = true;
namespace HalLuaHttp {
inline bool networkEnabled() { return networkAllowed; }
}  // namespace HalLuaHttp
