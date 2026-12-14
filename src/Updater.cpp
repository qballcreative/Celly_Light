// Celly Light - QBall Creative - MIT licence
#include "Updater.h"
#include "Config.h"
#include "Audio.h"
#include "Net.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <ArduinoJson.h>

namespace {
  String latestVer;
  String statusMsg;
  bool pending = false;
  bool running = false;
  uint32_t nextCheck = 60000;                        // first check a minute after start-up
  constexpr uint32_t CHECK_EVERY = 12UL * 3600 * 1000;
  constexpr uint32_t RETRY_AFTER = 3600UL * 1000;

  // -1 if a < b, 0 if equal, 1 if a > b ("0.1.23" style)
  int compareVersions(const char* a, const char* b) {
    int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
    sscanf(a, "%d.%d.%d", &x[0], &x[1], &x[2]);
    sscanf(b, "%d.%d.%d", &y[0], &y[1], &y[2]);
    for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
  }

  void prepare(HTTPClient& http, uint32_t timeoutMs) {
    http.setTimeout(timeoutMs);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setUserAgent("CellyLight/" CELLY_VERSION);
  }

  void fail(const String& msg) {
    statusMsg = msg;
    running = false;
    Serial.printf("[Update] %s\n", msg.c_str());
  }

  void install() {
    pending = false;
    running = true;
    statusMsg = "Installing version " + latestVer + "… keep it plugged in.";
    Serial.printf("[Update] downloading %s\n", latestVer.c_str());
    audio.stop();

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    prepare(http, 15000);
    String url = String(UPDATE_BASE_URL) + "/firmware/celly-light-" CELLY_FLASH_KEY "-update.bin";
    if (!http.begin(client, url)) return fail("Couldn't reach the update site.");
    int code = http.GET();
    if (code != 200) { http.end(); return fail("Download failed (HTTP " + String(code) + ")."); }
    int len = http.getSize();
    if (len <= 0) { http.end(); return fail("Download failed (unknown size)."); }
    if (!Update.begin(len)) { http.end(); return fail("Not enough room for the update."); }

    auto* stream = http.getStreamPtr();
    static uint8_t buf[2048];
    int got = 0;
    uint32_t lastData = millis();
    while (got < len) {
      size_t avail = stream->available();
      if (avail) {
        int n = stream->read(buf, min(avail, sizeof(buf)));
        if (n > 0) {
          if (Update.write(buf, n) != (size_t)n) { Update.abort(); http.end(); return fail("Writing the update failed."); }
          got += n;
          lastData = millis();
        }
      } else {
        if (!stream->connected()) break;
        if (millis() - lastData > 20000) break;   // no data for 20 s
        delay(2);
      }
    }
    http.end();
    if (got != len) { Update.abort(); return fail("Download stopped part-way. Try again."); }
    if (!Update.end(true)) return fail(String("Update failed: ") + Update.errorString());

    statusMsg = "Installed version " + latestVer + ". Restarting…";
    Serial.println("[Update] done, restarting");
    delay(800);
    ESP.restart();
  }
}

namespace Updater {
  bool check() {
    if (!Net::online()) { statusMsg = "Not online."; return false; }
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    prepare(http, 8000);
    String url = String(UPDATE_BASE_URL) + "/manifest-" CELLY_FLASH_KEY ".json";
    if (!http.begin(client, url)) { statusMsg = "Couldn't reach the update site."; return false; }
    int code = http.GET();
    if (code != 200) {
      http.end();
      statusMsg = "Update check failed (" + (code < 0 ? HTTPClient::errorToString(code) : "HTTP " + String(code)) + ").";
      return false;
    }
    String body = http.getString();
    http.end();
    JsonDocument d;
    if (deserializeJson(d, body) || !d["version"].is<const char*>()) { statusMsg = "Update check failed (bad version file)."; return false; }
    latestVer = d["version"].as<const char*>();
    statusMsg = available() ? "Version " + latestVer + " is available." : "Up to date.";
    Serial.printf("[Update] latest %s, installed %s\n", latestVer.c_str(), CELLY_VERSION);
    return true;
  }

  bool requestInstall() {
    if (pending || running) return true;
    if (!available() && !check()) return false;
    if (!available()) { statusMsg = "Already up to date."; return false; }
    pending = true;
    statusMsg = "Installing version " + latestVer + "… keep it plugged in.";
    return true;
  }

  void loop() {
    if (pending) { install(); return; }
    if ((int32_t)(millis() - nextCheck) >= 0 && Net::online()) {
      nextCheck = millis() + (check() ? CHECK_EVERY : RETRY_AFTER);
    }
  }

  bool available() { return latestVer.length() && compareVersions(latestVer.c_str(), CELLY_VERSION) > 0; }
  bool busy() { return pending || running; }
  const String& latest() { return latestVer; }
  const String& status() { return statusMsg; }
}
