// Celly Light - QBall Creative - MIT licence
#include "Net.h"
#include "Config.h"
#include "Settings.h"
#include "Leds.h"
#include "Improv.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <time.h>

namespace {
  bool apMode = false;
  WebServer* portal = nullptr;
  DNSServer dns;
  uint32_t lastRetry = 0;

  String htmlEscape(const String& in) {
    String out;
    for (size_t i = 0; i < in.length(); i++) {
      char c = in[i];
      if (c == '<') out += "&lt;"; else if (c == '>') out += "&gt;";
      else if (c == '&') out += "&amp;"; else if (c == '"') out += "&quot;";
      else out += c;
    }
    return out;
  }

  const char SETUP_HEAD[] PROGMEM = R"HTML(<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Celly Light Setup</title>
<style>body{font-family:system-ui,sans-serif;background:#0d1117;color:#e6edf3;max-width:420px;margin:auto;padding:20px}
h1{font-size:1.4rem}select,input,button{width:100%;padding:12px;margin:6px 0 14px;border-radius:8px;border:1px solid #30363d;
background:#161b22;color:#e6edf3;font-size:1rem;box-sizing:border-box}button{background:#d62828;border:none;font-weight:700}
small{color:#8b949e}</style></head><body><h1>🚨 Celly Light Setup</h1>
<p>Choose your home WiFi. Celly Light will restart and join it.</p><form method="POST" action="/save">)HTML";

  const char SETUP_TAIL[] PROGMEM = R"HTML(<label>Password</label><input name="pass" type="password" autocomplete="off">
<button type="submit">Save &amp; Connect</button></form>
<small>After it restarts, reconnect your phone to home WiFi and open <b>cellylight.local</b>.</small></body></html>)HTML";

  void handleSetupPage() {
    String page = FPSTR(SETUP_HEAD);
    int n = WiFi.scanNetworks();
    page += "<label>Network</label><select name=\"ssid\">";
    for (int i = 0; i < n; i++) {
      String s = htmlEscape(WiFi.SSID(i));
      if (s.length()) page += "<option value=\"" + s + "\">" + s + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
    }
    page += "</select><label>…or type it</label><input name=\"ssid2\" autocomplete=\"off\">";
    page += FPSTR(SETUP_TAIL);
    portal->send(200, "text/html", page);
  }

  void handleSave() {
    String ssid = portal->arg("ssid2");
    ssid.trim();
    if (ssid.length() == 0) ssid = portal->arg("ssid");
    if (ssid.length() == 0) { portal->send(400, "text/plain", "Pick a network."); return; }
    strncpy(settings.wifiSsid, ssid.c_str(), sizeof(settings.wifiSsid) - 1);
    strncpy(settings.wifiPass, portal->arg("pass").c_str(), sizeof(settings.wifiPass) - 1);
    settingsSave();
    portal->send(200, "text/html",
      "<html><body style='font-family:sans-serif;background:#0d1117;color:#eee;padding:20px'>"
      "<h2>Saved. Restarting…</h2><p>Open <b>cellylight.local</b> on your home WiFi in a minute.</p></body></html>");
    delay(1500);
    ESP.restart();
  }

  void startSetupMode() {
    apMode = true;
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(SETUP_AP_NAME);
    dns.start(53, "*", WiFi.softAPIP());
    portal = new WebServer(80);
    portal->on("/", handleSetupPage);
    portal->on("/save", HTTP_POST, handleSave);
    portal->onNotFound(handleSetupPage);              // captive portal: everything goes to setup
    portal->begin();
    leds.setEffect(LedEffect::Setup);
    Serial.printf("[Net] Setup hotspot '%s' at %s\n", SETUP_AP_NAME, WiFi.softAPIP().toString().c_str());
  }

  bool tryConnect(uint32_t timeoutMs) {
    if (strlen(settings.wifiSsid) == 0) return false;
    WiFi.begin(settings.wifiSsid, settings.wifiPass);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) { delay(50); Improv::poll(); }
    return WiFi.status() == WL_CONNECTED;
  }
}

void Net::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_HOST);
  WiFi.setAutoReconnect(true);
  leds.setEffect(LedEffect::Connecting);

  if (!tryConnect(20000)) {
    startSetupMode();
    return;
  }
  Serial.printf("[Net] Joined '%s' at %s\n", settings.wifiSsid, WiFi.localIP().toString().c_str());
  MDNS.begin(MDNS_HOST);
  MDNS.addService("http", "tcp", 80);
  configTime(0, 0, "pool.ntp.org", "time.google.com");   // UTC; the phone shows local time
}

void Net::loop() {
  if (!apMode) return;
  dns.processNextRequest();
  portal->handleClient();
  // Saved WiFi but it was down (e.g. after a power cut): keep retrying in the background
  if (strlen(settings.wifiSsid) && millis() - lastRetry > 120000) {
    lastRetry = millis();
    WiFi.begin(settings.wifiSsid, settings.wifiPass);
  }
  if (strlen(settings.wifiSsid) && WiFi.status() == WL_CONNECTED) {
    Serial.println("[Net] Home WiFi is back, restarting");
    delay(500);
    ESP.restart();
  }
}

bool Net::online() { return !apMode && WiFi.status() == WL_CONNECTED; }
bool Net::setupMode() { return apMode; }
bool Net::clockSet() { return time(nullptr) > 1700000000; }
String Net::ip() { return apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }
