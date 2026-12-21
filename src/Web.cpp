// Celly Light - QBall Creative - MIT licence
#include "Updater.h"
#include "Web.h"
#include "Config.h"
#include "Settings.h"
#include "Teams.h"
#include "Leds.h"
#include "Audio.h"
#include "Horns.h"
#include "Celly.h"
#include "Net.h"
#include "Page.h"
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Update.h>

namespace {
  WebServer server(80);
  String uploadError;
  bool uploadOk = false;

  const char* stateName(GameState s) {
    switch (s) {
      case GameState::Scheduled:    return "scheduled";
      case GameState::PreGame:      return "pregame";
      case GameState::Live:         return "live";
      case GameState::Intermission: return "intermission";
      case GameState::Final:        return "final";
      default:                      return "none";
    }
  }

  String hex(uint32_t c) { char b[8]; snprintf(b, sizeof(b), "#%06lX", (unsigned long)(c & 0xFFFFFF)); return b; }
  uint32_t parseHex(const char* s, uint32_t fallback) {
    if (!s || *s != '#' || strlen(s) != 7) return fallback;
    return strtoul(s + 1, nullptr, 16);
  }

  void sendJson(JsonDocument& doc, int code = 200) {
    String out;
    serializeJson(doc, out);
    server.send(code, "application/json", out);
  }

  void sendState() {
    JsonDocument d;
    d["version"] = CELLY_VERSION;
    d["name"] = settings.deviceName;
    d["ip"] = Net::ip();
    d["on"] = Celly::isOn();
    d["onFor"] = Celly::onForGame();
    d["message"] = Celly::statusMessage();
    d["follow"] = settings.follow;
    d["cheer"] = Celly::team();
    JsonArray favs = d["favorites"].to<JsonArray>();
    for (uint8_t i = 0; i < settings.favoriteCount; i++) favs.add(settings.favorites[i]);
    JsonArray prs = d["prompts"].to<JsonArray>();
    for (uint8_t i = 0; i < settings.promptCount; i++) prs.add(settings.promptTeams[i]);

    JsonArray xs = d["extras"].to<JsonArray>();           // "Also watching" games
    for (uint8_t i = 0; i < Celly::extraCount(); i++) {
      const ExtraGame& x = Celly::extra(i);
      JsonObject o = xs.add<JsonObject>();
      o["id"] = x.game.id;
      o["team"] = x.team;
      o["alert"] = (uint8_t)x.alert;
      o["loaded"] = x.game.valid;
      o["home"] = x.game.home;
      o["away"] = x.game.away;
      o["homeScore"] = x.game.homeScore;
      o["awayScore"] = x.game.awayScore;
      o["state"] = stateName(x.game.state);
      o["period"] = x.game.period;
      o["start"] = (uint32_t)x.game.startUtc;
    }
    d["maxExtras"] = MAX_EXTRA_GAMES;

    const GameInfo& g = Celly::game();
    JsonObject jg = d["game"].to<JsonObject>();
    jg["valid"] = g.valid;
    if (g.valid) {
      jg["id"] = g.id;
      jg["home"] = g.home;
      jg["away"] = g.away;
      jg["homeScore"] = g.homeScore;
      jg["awayScore"] = g.awayScore;
      jg["state"] = stateName(g.state);
      jg["period"] = g.period;
      jg["start"] = (uint32_t)g.startUtc;
    }

    d["leagueError"] = leagueError;
    JsonObject up = d["update"].to<JsonObject>();
    up["latest"] = Updater::latest();
    up["available"] = Updater::available();
    up["busy"] = Updater::busy();
    up["status"] = Updater::status();
    JsonObject s = d["settings"].to<JsonObject>();
    s["goalMode"] = (uint8_t)settings.goalColorMode;
    s["goalColor"] = hex(settings.goalCustomColor);
    s["brightness"] = settings.brightness;
    s["brightnessCap"] = BRIGHTNESS_CAP;
    s["idleGlow"] = settings.idleGlow;
    s["idleBrightness"] = settings.idleBrightness;
    s["flashHz"] = settings.flashHz;
    s["idleMode"] = (uint8_t)settings.idleColorMode;
    s["idleLeds"] = settings.idleLeds;
    s["idleColor"] = hex(settings.idleCustomColor);
    s["reverse"] = settings.reverseRotation;
    s["pixels"] = settings.pixelCount;
    s["volume"] = settings.volume;
    s["delay"] = settings.broadcastDelaySec;
    s["celebrationSec"] = settings.celebrationSec;
    s["win"] = settings.winCelebration;
    s["alwaysOn"] = settings.alwaysOn;
    s["manual"] = settings.manualGoals ? 1 : 0;
    s["zeroDelay"] = settings.zeroDelayEachGame;
    s["topic"] = settings.ntfyTopic;
    s["lead"] = settings.notifyLeadMin;
    s["name"] = settings.deviceName;

    JsonDocument horns;
    deserializeJson(horns, Horns::listJson());
    d["horns"] = horns;
    d["storageUsedKB"] = (uint32_t)(Horns::usedBytes() / 1024);
    d["storageTotalKB"] = (uint32_t)(Horns::totalBytes() / 1024);
    bool hq = Horns::totalBytes() / 1024 >= HQ_MIN_STORAGE_KB;
    d["maxFavorites"] = MAX_FAVORITES;
    d["hornRate"] = hq ? 22050 : 11025;
    d["hornMaxSec"] = hq ? MAX_HORN_SEC_HQ : MAX_HORN_SEC;
    sendJson(d);
  }

  void sendTeams() {
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    for (size_t i = 0; i < TEAM_COUNT; i++) {
      JsonObject t = a.add<JsonObject>();
      t["code"] = TEAMS[i].code;
      t["name"] = TEAMS[i].name;
      t["primary"] = hex(TEAMS[i].primary);
      t["secondary"] = hex(TEAMS[i].secondary);
    }
    sendJson(d);
  }

  // GET /api/games?date=YYYY-MM-DD: all games that day (the phone sends its local date).
  // Cached for a minute.
  GameInfo todays[20];
  int todaysCount = -1;
  uint32_t todaysAt = 0;
  char todaysDate[11] = {0};
  void sendGames() {
    char date[11];
    String q = server.arg("date");
    if (q.length() == 10 && q[4] == '-' && q[7] == '-') strlcpy(date, q.c_str(), sizeof(date));
    else { time_t t = time(nullptr) - 5 * 3600; strftime(date, sizeof(date), "%Y-%m-%d", gmtime(&t)); }  // ~Eastern
    if (todaysCount < 0 || strcmp(date, todaysDate) || millis() - todaysAt > 60000) {
      int n = activeLeague().gamesOn(date, todays, 20);
      if (n >= 0) { todaysCount = n; todaysAt = millis(); strlcpy(todaysDate, date, sizeof(todaysDate)); }
      else todaysCount = -1;
    }
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    for (int i = 0; i < todaysCount; i++) {
      const GameInfo& g = todays[i];
      JsonObject o = a.add<JsonObject>();
      o["id"] = g.id;
      o["home"] = g.home;
      o["away"] = g.away;
      o["homeScore"] = g.homeScore;
      o["awayScore"] = g.awayScore;
      o["state"] = stateName(g.state);
      o["period"] = g.period;
      o["start"] = (uint32_t)g.startUtc;
    }
    if (todaysCount < 0) { server.send(503, "text/plain", leagueError.length() ? "Couldn't load today's games: " + leagueError : String("Couldn't load today's games.")); return; }
    sendJson(d);
  }

  // POST /api/game  ?on=<id|0>[&team=XXX]  ?off=1[&all=1]  ?skip=<id>  ?test=goal|win
  //                ?watch=<id>&team=XXX&alert=0|1|2 (also watch: horn+light / flash+phone / phone only)  ?unwatch=<id>
  void handleGame() {
    if (server.hasArg("watch")) Celly::watchExtra(strtoul(server.arg("watch").c_str(), nullptr, 10), server.arg("team").c_str(),
                                                  (ExtraAlert)constrain(server.arg("alert").toInt(), 0, 2));
    else if (server.hasArg("unwatch")) Celly::unwatchExtra(strtoul(server.arg("unwatch").c_str(), nullptr, 10));
    else if (server.hasArg("off") && server.arg("all") == "1") Celly::switchOffAll("web");
    else if (server.hasArg("on")) Celly::switchOn(strtoul(server.arg("on").c_str(), nullptr, 10), "web",
                                             server.hasArg("team") ? server.arg("team").c_str() : nullptr);
    else if (server.hasArg("off")) Celly::switchOff("web");
    else if (server.hasArg("skip")) Celly::skip(strtoul(server.arg("skip").c_str(), nullptr, 10));
    else if (server.hasArg("sync")) Celly::syncToTv(true);
    else if (server.hasArg("goal")) Celly::manualGoal();
    else if (server.arg("test") == "goal") Celly::testGoal();
    else if (server.arg("test") == "win") Celly::testWin();
    sendState();
  }

  // POST /api/settings  JSON body with any subset of the "settings" keys
  void handleSettings() {
    JsonDocument b;
    if (deserializeJson(b, server.arg("plain"))) { server.send(400, "text/plain", "Bad JSON"); return; }
    if (b["goalMode"].is<int>()) settings.goalColorMode = (ColorMode)constrain(b["goalMode"].as<int>(), 0, 4);
    if (b["goalColor"].is<const char*>()) settings.goalCustomColor = parseHex(b["goalColor"], settings.goalCustomColor);
    if (b["brightness"].is<int>()) settings.brightness = constrain(b["brightness"].as<int>(), 5, BRIGHTNESS_CAP);
    if (b["idleGlow"].is<bool>()) settings.idleGlow = b["idleGlow"];
    if (b["flashHz"].is<int>()) settings.flashHz = constrain(b["flashHz"].as<int>(), 1, 10);
    if (b["idleBrightness"].is<int>()) settings.idleBrightness = constrain(b["idleBrightness"].as<int>(), 1, 100);
    if (b["idleLeds"].is<int>()) { int v = b["idleLeds"].as<int>(); settings.idleLeds = (v == 1 || v == 4) ? v : 0; }
    if (b["idleMode"].is<int>()) settings.idleColorMode = (ColorMode)constrain(b["idleMode"].as<int>(), 1, 4);
    if (b["idleColor"].is<const char*>()) settings.idleCustomColor = parseHex(b["idleColor"], settings.idleCustomColor);
    if (b["reverse"].is<bool>()) settings.reverseRotation = b["reverse"];
    if (b["pixels"].is<int>()) settings.pixelCount = constrain(b["pixels"].as<int>(), 1, MAX_PIXELS);
    if (b["volume"].is<int>()) settings.volume = constrain(b["volume"].as<int>(), 0, 100);
    if (b["delay"].is<int>()) settings.broadcastDelaySec = constrain(b["delay"].as<int>(), 0, MAX_BROADCAST_DELAY);
    if (b["celebrationSec"].is<int>()) settings.celebrationSec = constrain(b["celebrationSec"].as<int>(), 3, MAX_CELEBRATION_SEC);
    if (b["win"].is<bool>()) settings.winCelebration = b["win"];
    if (b["alwaysOn"].is<bool>()) settings.alwaysOn = b["alwaysOn"];
    if (b["manual"].is<int>()) settings.manualGoals = b["manual"].as<int>() == 1;
    if (b["zeroDelay"].is<bool>()) settings.zeroDelayEachGame = b["zeroDelay"];
    if (b["lead"].is<int>()) settings.notifyLeadMin = constrain(b["lead"].as<int>(), 5, 180);
    if (b["topic"].is<const char*>()) {
      String t;
      for (const char* p = b["topic"]; *p && t.length() < 64; p++) if (isalnum(*p) || *p == '-' || *p == '_') t += *p;
      if (t.length() >= 6) strlcpy(settings.ntfyTopic, t.c_str(), sizeof(settings.ntfyTopic));
    }
    if (b["name"].is<const char*>()) strlcpy(settings.deviceName, b["name"], sizeof(settings.deviceName));
    settingsSave();
    Celly::settingsChanged();
    sendState();
  }

  // POST /api/favorites  ?set=EDM,CGY,...  ?follow=EDM (primary team)  ?prompt=TOR&on=1|0
  void handleFavorites() {
    if (server.hasArg("set")) {
      String csv = server.arg("set");
      char keep[MAX_FAVORITES][4];
      uint8_t n = 0;
      int start = 0;
      while (start < (int)csv.length() && n < MAX_FAVORITES) {
        int comma = csv.indexOf(',', start);
        if (comma < 0) comma = csv.length();
        const Team* t = findTeam(csv.substring(start, comma).c_str());
        bool dup = false;
        for (uint8_t i = 0; t && i < n; i++) if (!strcmp(keep[i], t->code)) dup = true;
        if (t && !dup) strcpy(keep[n++], t->code);
        start = comma + 1;
      }
      bool hasPrimary = false;                  // the primary team can't be removed here
      for (uint8_t i = 0; i < n; i++) if (!strcmp(keep[i], settings.follow)) hasPrimary = true;
      if (!hasPrimary) {
        if (n == MAX_FAVORITES) n--;
        memmove(keep[1], keep[0], n * 4);
        strcpy(keep[0], settings.follow);
        n++;
      }
      if (n > 0) {
        memcpy(settings.favorites, keep, sizeof(keep));
        settings.favoriteCount = n;
        prunePrompts();
        settingsSave();
        Horns::pruneNonFavorites();
      }
    }
    if (server.hasArg("follow")) Celly::followTeam(server.arg("follow").c_str());
    if (server.hasArg("prompt")) {
      setPromptFor(server.arg("prompt").c_str(), server.arg("on") == "1");
      settingsSave();
    }
    sendState();
  }

  void handleHornDelete() {
    Horns::remove(server.arg("team").c_str());
    sendState();
  }

  // Horn upload: browser converts to WAV first. /api/horn?team=EDM&size=BYTES
  void handleHornUpload() {
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      uploadError = "";
      uploadOk = Horns::beginUpload(server.arg("team").c_str(), server.arg("size").toInt(), uploadError);
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (uploadOk && !Horns::writeUpload(up.buf, up.currentSize)) { uploadOk = false; uploadError = "Write failed (storage full?)."; }
    } else if (up.status == UPLOAD_FILE_END) {
      if (uploadOk && !Horns::endUpload()) { uploadOk = false; uploadError = "File not usable."; }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      Horns::abortUpload();
      uploadOk = false;
      uploadError = "Upload interrupted.";
    }
  }

  void handleHornDone() {
    if (!uploadOk) { server.send(400, "text/plain", uploadError.length() ? uploadError : "Upload failed."); return; }
    sendState();
  }

  // Firmware update (.bin) from the Device tab
  void handleOtaUpload() {
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      audio.stop();
      uploadOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (uploadOk && Update.write(up.buf, up.currentSize) != up.currentSize) uploadOk = false;
    } else if (up.status == UPLOAD_FILE_END) {
      uploadOk = uploadOk && Update.end(true);
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      Update.abort();
      uploadOk = false;
    }
  }

  void handleOtaDone() {
    server.send(uploadOk ? 200 : 500, "text/plain", uploadOk ? "Updated. Restarting…" : "Update failed.");
    if (uploadOk) { delay(800); ESP.restart(); }
  }
}

void Web::begin() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGE_HTML); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/teams", HTTP_GET, sendTeams);
  server.on("/api/game", HTTP_POST, handleGame);
  server.on("/api/games", HTTP_GET, sendGames);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/favorites", HTTP_POST, handleFavorites);
  server.on("/api/horn", HTTP_POST, handleHornDone, handleHornUpload);
  server.on("/api/horn-delete", HTTP_POST, handleHornDelete);
  server.on("/api/notify-test", HTTP_POST, []() { Celly::sendTestNotice(); sendState(); });
  server.on("/api/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  server.on("/api/update-check", HTTP_POST, []() { Updater::check(); sendState(); });
  server.on("/api/update-install", HTTP_POST, []() { Updater::requestInstall(); sendState(); });
  server.on("/api/restart", HTTP_POST, []() { server.send(200, "text/plain", "Restarting…"); delay(500); ESP.restart(); });
  server.on("/api/wifi-reset", HTTP_POST, []() {
    server.send(200, "text/plain", "WiFi cleared. Join the Celly-Light-Setup hotspot.");
    settingsClearWifi();
    delay(500);
    ESP.restart();
  });
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
}

void Web::loop() { server.handleClient(); }
