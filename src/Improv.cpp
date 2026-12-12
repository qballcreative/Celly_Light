// Celly Light - QBall Creative - MIT licence
#include "Improv.h"
#include "ImprovProto.h"
#include "Config.h"
#include "Settings.h"
#include <WiFi.h>

namespace {
  improv::Parser parser;

  void send(uint8_t type, const uint8_t* data, uint8_t len) {
    uint8_t out[270];
    size_t n = improv::build(out, type, data, len);
    Serial.write(out, n);
    Serial.flush();
  }
  void sendState(uint8_t s) { send(improv::CURRENT_STATE, &s, 1); }
  void sendError(uint8_t e) { send(improv::ERROR_STATE, &e, 1); }
  void sendResult(uint8_t cmd, const char* const* strs, int n) {
    uint8_t body[256];
    size_t l = improv::rpcResult(body, cmd, strs, n);
    if (l) send(improv::RPC_RESULT, body, (uint8_t)l);
  }
  String url() { return String("http://") + MDNS_HOST + ".local"; }
  bool connected() { return WiFi.status() == WL_CONNECTED; }

  void handleWifi(const uint8_t* d, uint8_t len) {
    char ssid[sizeof(settings.wifiSsid)], pass[sizeof(settings.wifiPass)];
    if (!improv::parseWifi(d, len, ssid, sizeof(ssid), pass, sizeof(pass))) { sendError(improv::ERR_INVALID_RPC); return; }
    sendState(improv::STATE_PROVISIONING);
    if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid, pass);
    uint32_t start = millis();
    while (!connected() && millis() - start < 15000) delay(50);
    if (!connected()) {
      sendError(improv::ERR_UNABLE_TO_CONNECT);
      sendState(improv::STATE_AUTHORIZED);
      return;
    }
    strncpy(settings.wifiSsid, ssid, sizeof(settings.wifiSsid) - 1);
    strncpy(settings.wifiPass, pass, sizeof(settings.wifiPass) - 1);
    settingsSave();
    sendState(improv::STATE_PROVISIONED);
    String u = url();
    const char* strs[] = {u.c_str()};
    sendResult(improv::CMD_WIFI_SETTINGS, strs, 1);
    Serial.println("[Improv] WiFi saved, restarting");
    delay(1500);
    ESP.restart();                                   // normal start-up: joins WiFi, opens the control page
  }

  void handle(const uint8_t* d, uint8_t len) {
    if (len < 2) { sendError(improv::ERR_INVALID_RPC); return; }
    switch (d[0]) {
      case improv::CMD_WIFI_SETTINGS: handleWifi(d, len); break;
      case improv::CMD_GET_STATE: {
        // Already set up (WiFi saved) counts as provisioned even while it is still joining after a
        // restart, so the installer offers "Visit device" instead of asking for the WiFi again.
        bool setUp = connected() || settings.wifiSsid[0];
        sendState(setUp ? improv::STATE_PROVISIONED : improv::STATE_AUTHORIZED);
        if (setUp) { String u = url(); const char* s[] = {u.c_str()}; sendResult(improv::CMD_GET_STATE, s, 1); }
        break;
      }
      case improv::CMD_GET_INFO: {
        const char* s[] = {"Celly Light", CELLY_VERSION, "ESP32-S3", "Celly Light"};
        sendResult(improv::CMD_GET_INFO, s, 4);
        break;
      }
      case improv::CMD_GET_NETWORKS: {
        int n = WiFi.scanNetworks();
        for (int i = 0; i < n; i++) {
          String ssid = WiFi.SSID(i), rssi = String(WiFi.RSSI(i));
          if (!ssid.length()) continue;
          const char* s[] = {ssid.c_str(), rssi.c_str(), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"};
          sendResult(improv::CMD_GET_NETWORKS, s, 3);
        }
        WiFi.scanDelete();
        sendResult(improv::CMD_GET_NETWORKS, nullptr, 0);   // empty result = end of list
        break;
      }
      default: sendError(improv::ERR_UNKNOWN_RPC); break;
    }
  }
}

bool Improv::feed(uint8_t b) {
  improv::Feed f = parser.feed(b);
  if (f == improv::NOT_IMPROV) return false;
  if (f == improv::PACKET && parser.type == improv::RPC) {
    uint8_t copy[256]; uint8_t len = parser.len;       // copy: handling may print to serial
    memcpy(copy, parser.data, len);
    handle(copy, len);
  }
  return true;
}

void Improv::poll() {
  while (Serial.available()) feed((uint8_t)Serial.read());
}
