#pragma once

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Memory.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

#include "network/NotesKeyStore.h"
#include "util/QrUtils.h"

namespace ink {
class NotesPhoneSetup {
 public:
  ~NotesPhoneSetup() { stop(); }
  bool start() {
    stop();
    const auto mode = WiFi.getMode();
    if (mode != WIFI_MODE_NULL && mode != WIFI_MODE_STA) return false;
    server = makeUniqueNoThrow<WebServer>(IPAddress(192, 168, 4, 1), 80);
    if (!server) return false;
    // Enable the radio before generating session credentials to feed the hardware RNG.
    if (!WiFi.mode(mode == WIFI_MODE_STA ? WIFI_AP_STA : WIFI_AP)) {
      stop();
      return false;
    }
    ownsAp = true;
    char password[33];
    randomHex(password);
    char token[33];
    randomHex(token);
    String name = String("Sticky-Notes-") + String(token).substring(0, 6);
    if (!WiFi.softAP(name.c_str(), password, 1, false, 1) || WiFi.softAPIP() != IPAddress(192, 168, 4, 1)) {
      stop();
      return false;
    }
    wifiQr = String("WIFI:T:WPA;S:") + name + ";P:" + password + ";;";
    String path = String("/") + token;
    pageQr = String("http://192.168.4.1") + path;
    server->on(path.c_str(), HTTP_GET, [this] {
      server->sendHeader("Cache-Control", "no-store");
      server->sendHeader("Referrer-Policy", "no-referrer");
      server->sendHeader("Content-Security-Policy", "default-src 'none'; form-action 'self'; frame-ancestors 'none'");
      server->send(
          200, "text/html; charset=utf-8",
          R"HTML(<!doctype html><meta name="viewport" content="width=device-width, initial-scale=1"><title>Sticky Notes setup</title><h1>Sticky Notes</h1><form method="post" autocomplete="off"><label>Paste your OpenAI API key <input type="password" name="key" required maxlength="512" autocomplete="off"></label><button>Send to Sticky</button></form><p>Confirm Save on the Sticky. The key is stored on its SD card.</p>)HTML");
    });
    server->on(path.c_str(), HTTP_POST, [this] {
      server->sendHeader("Cache-Control", "no-store");
      auto value = server->arg("key");
      if (pending.size || server->args() != 1 || !notes::keys::valid(value.c_str(), value.length())) {
        server->send(400, "text/plain", "Invalid key or already received.");
        return;
      }
      pending.size = value.length();
      memcpy(pending.bytes, value.c_str(), pending.size);
      server->send(200, "text/plain", "Received. Confirm Save on your Sticky.");
    });
    server->begin();
    started = millis();
    return true;
  }

  const char* poll() {
    if (!server || millis() - started >= 300000) {
      stop();
      return "expired";
    }
    if (!pending.size) server->handleClient();
    return pending.size ? "received" : "waiting";
  }
  bool save() {
    if (!server || millis() - started >= 300000 || !pending.size) return false;
    if (!notes::keys::save(pending.bytes, pending.size)) return false;
    stop();
    return true;
  }
  void draw(GfxRenderer& renderer, bool page, int x, int y, int side) {
    if (server) QrUtils::drawQrCode(renderer, Rect{x, y, side, side}, (page ? pageQr : wifiQr).c_str());
  }
  void stop() {
    server.reset();
    if (ownsAp) WiFi.softAPdisconnect(true);
    ownsAp = false;
    pending.size = 0;
    volatile char* p = pending.bytes;
    for (size_t i = 0; i < sizeof(pending.bytes); ++i) p[i] = 0;
    pageQr = "";
    wifiQr = "";
  }

 private:
  static void randomHex(char (&out)[33]) {
    uint8_t bytes[16];
    esp_fill_random(bytes, sizeof(bytes));
    for (size_t i = 0; i < sizeof(bytes); ++i) {
      constexpr char hex[] = "0123456789abcdef";
      out[2 * i] = hex[bytes[i] >> 4];
      out[2 * i + 1] = hex[bytes[i] & 15];
    }
    out[32] = 0;
  }
  std::unique_ptr<WebServer> server;
  notes::keys::Buffer pending;
  String wifiQr, pageQr;
  unsigned long started = 0;
  bool ownsAp = false;
};
}  // namespace ink
#endif
