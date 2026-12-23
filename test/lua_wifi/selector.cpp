// Exact production selector admission/loop prefix, completion and teardown;
// existing scan/association/native credential UI remains a device seam.
#include <cassert>
#include <cstdint>
#include <functional>
#include <iostream>
#include <string>
#define SIMULATOR 1
#define LOG_DBG(...) ((void)0)
struct Rect {
  int x, y, width, height;
};
namespace TouchActionButtons {
struct Layout {
  Rect box;
};
Layout vertical(Rect r, int) { return {r}; }
int indexAt(Layout l, int x, int y) {
  auto r = l.box;
  return x >= r.x && y >= r.y && x < r.x + r.width && y < r.y + r.height ? 0 : -1;
}
}  // namespace TouchActionButtons
#include "cancel-layout.inc"
struct Input {
  bool tap = false;
  int x = 0, y = 0;
  bool wasScreenTapped(int& a, int& b) {
    a = x;
    b = y;
    return tap;
  }
};
struct Theme {
  static Theme& getInstance() {
    static Theme t;
    return t;
  }
  Rect getScreenSafeArea(int, bool, bool) { return {0, 0, 480, 800}; }
};
using UITheme = Theme;
uint32_t now = 0;
unsigned long millis() { return now; }
void delay(int) {}
constexpr int WIFI_OFF = 0;
struct {
  int disconnects = 0, scans = 0;
  void scanDelete() { ++scans; }
  void disconnect(bool) { ++disconnects; }
  void mode(int) {}
} WiFi;
struct WifiResult {
  bool connected = false;
  std::string ssid, ip;
};
struct ActivityResult {
  bool isCancelled = false;
  WifiResult data;
};
struct Activity {
  void onExit() {};
};
enum class WifiSelectionState { SCANNING, AUTO_CONNECTING, CONNECTING, NETWORK_LIST };
struct WifiSelectionActivity : Activity {
  std::function<bool()> connectionWanted;
  unsigned long savedConnectionStarted = 0;
  bool tearDownWifiOnExit = true, finished = false, continued = false;
  WifiSelectionState state = WifiSelectionState::SCANNING;
  std::string selectedSSID, connectedIP;
  Input mappedInput;
  int renderer = 0;
  ActivityResult result;
  void finish() { finished = true; }
  void setResult(ActivityResult r) { result = std::move(r); }
  void loop();
  void onComplete(bool);
  void onExit();
};
#include "selector-production.inc"
int main() {
  bool wanted = true;
  for (int w : {480, 800}) {
    auto l = connectionCancelLayout({0, 0, w, w == 480 ? 800 : 480});
    assert(l.box.width == w - 32 && l.box.height == 56);
    assert(TouchActionButtons::indexAt(l, 20, l.box.y + 10) == 0);
  }
  WifiSelectionActivity a;
  a.connectionWanted = [&] { return wanted; };
  a.loop();
  assert(!a.finished && a.continued);
  a.state = WifiSelectionState::NETWORK_LIST;
  a.continued = false;
  a.loop();
  assert(!a.finished && a.continued);  // no saved networks: retain native selection fallback
  a.state = WifiSelectionState::AUTO_CONNECTING;
  a.mappedInput.tap = true;
  a.mappedInput.x = 30;
  a.mappedInput.y = 750;
  a.loop();
  assert(a.finished && a.result.isCancelled);
  a.onExit();
  assert(WiFi.disconnects == 1);
  WifiSelectionActivity b;
  b.connectionWanted = [&] { return wanted; };
  now = 120000;
  b.loop();
  assert(b.finished && b.result.isCancelled);
  b.onExit();
  now = 0;
  WifiSelectionActivity c;
  c.connectionWanted = [&] { return wanted; };
  c.onComplete(true);
  assert(!c.result.isCancelled && !c.tearDownWifiOnExit);
  int before = WiFi.disconnects;
  c.onExit();
  assert(WiFi.disconnects == before);
  WifiSelectionActivity d;
  d.connectionWanted = [&] { return wanted; };
  wanted = false;
  d.onComplete(true);
  assert(d.result.isCancelled);
  d.onExit();
  assert(WiFi.disconnects == before + 1);
  wanted = true;
  WifiSelectionActivity e;
  e.connectionWanted = [&] { return wanted; };
  e.onComplete(true);
  wanted = false;
  e.onExit();
  assert(WiFi.disconnects == before + 2);  // invalidation after success but before pop
  WifiSelectionActivity ordinary;
  now = 999999;
  ordinary.loop();
  assert(!ordinary.finished && ordinary.continued);  // default callers keep existing behavior
  std::cout << "PASS exact production selector loop gates/completion/exit: native selection fallback, 120s deadline, "
               "visible cancel hit geometry, late cancellation, owned cleanup, ordinary caller isolation\n";
}
