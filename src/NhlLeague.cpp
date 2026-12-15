// Celly Light - QBall Creative - MIT licence
// NHL score data from the public (unofficial) NHL web API, read directly by the device.
#include "Config.h"
#include "League.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <type_traits>

String leagueError;

namespace {
  // The WiFi client's readBytes() doesn't wait: it returns 0 the moment its TLS buffer is empty,
  // even mid-reply, and the JSON parser then reports IncompleteInput. This wrapper waits for more
  // data (up to a timeout) while the connection is still open.
  template <class C> class WaitingStream : public Stream {
    C& c_;
    uint32_t wait_;
    bool waitData() {
      uint32_t t0 = millis();
      while (!c_.available()) {
        if (!c_.connected() || millis() - t0 > wait_) return false;
        delay(2);
      }
      return true;
    }
  public:
    WaitingStream(C& c, uint32_t waitMs) : c_(c), wait_(waitMs) {}
    int available() override { return c_.available(); }
    int read() override { return waitData() ? c_.read() : -1; }
    int peek() override { return waitData() ? c_.peek() : -1; }
    size_t write(uint8_t) override { return 0; }
  };

  const char* API = "https://api-web.nhle.com/v1";

  time_t parseUtc(const char* s) {                       // "2026-12-04T01:00:00Z"
    int y, mo, d, h, mi, se;
    if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
    // days from civil date (no timezone involved)
    y -= mo <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = era * 146097L + (long)doe - 719468L;
    return (time_t)(days * 86400L + h * 3600L + mi * 60L + se);
  }

  GameState parseState(const char* s) {
    if (!s) return GameState::None;
    if (!strcmp(s, "FUT")) return GameState::Scheduled;
    if (!strcmp(s, "PRE")) return GameState::PreGame;
    if (!strcmp(s, "LIVE") || !strcmp(s, "CRIT")) return GameState::Live;
    if (!strcmp(s, "FINAL") || !strcmp(s, "OFF")) return GameState::Final;
    return GameState::Scheduled;
  }

  // GET a URL and parse it with a filter so only the fields we need use memory.
  bool getJsonOnce(const String& url, JsonDocument& doc, JsonDocument& filter) {
    WiFiClientSecure client;
    client.setInsecure();                                // no certificate store on the device
    HTTPClient http;
    http.useHTTP10(true);                                // no chunked encoding: lets us stream-parse
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS); // handled below: the API can send a relative Location
    http.setTimeout(8000);
    String target = url;
    int code = 0;
    for (int hop = 0; hop < 3; hop++) {
      if (!http.begin(client, target)) { leagueError = "Can't open " + target; return false; }
      http.setUserAgent("CellyLight/" CELLY_VERSION);
      const char* keep[] = {"Location"};
      http.collectHeaders(keep, 1);
      code = http.GET();
      if (code < 300 || code >= 400) break;
      String loc = http.header("Location");
      http.end();
      if (loc.length() == 0) break;
      if (loc.startsWith("/")) loc = "https://api-web.nhle.com" + loc;
      target = loc;
    }
    if (code != 200) {
      Serial.printf("[NHL] HTTP %d for %s\n", code, target.c_str());
      if (code < 0) leagueError = String("Connection failed (") + HTTPClient::errorToString(code) + ")";
      else leagueError = String("NHL server answered ") + code;
      leagueError += " for " + target;
      http.end();
      return false;
    }
    auto& raw = http.getStream();
    WaitingStream<std::remove_reference_t<decltype(raw)>> body(raw, 10000);
    body.setTimeout(10000);
    DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
    http.end();
    if (err) { Serial.printf("[NHL] JSON error: %s\n", err.c_str()); leagueError = String("Couldn't read NHL data (") + err.c_str() + ")"; }
    else leagueError = "";
    return !err;
  }

  bool getJson(const String& url, JsonDocument& doc, JsonDocument& filter) {
    for (int attempt = 0; attempt < 2; attempt++) {
      doc.clear();
      if (getJsonOnce(url, doc, filter)) return true;
      delay(300);
    }
    return false;
  }

  void readTeams(JsonVariantConst g, GameInfo& out) {
    strlcpy(out.home, g["homeTeam"]["abbrev"] | "", sizeof(out.home));
    strlcpy(out.away, g["awayTeam"]["abbrev"] | "", sizeof(out.away));
    out.homeScore = g["homeTeam"]["score"] | 0;          // absent before puck drop
    out.awayScore = g["awayTeam"]["score"] | 0;
  }
}

class NhlLeague : public League {
public:
  const char* name() const override { return "NHL"; }

  bool findNextGame(const char* team, GameInfo& out) override {
    JsonDocument filter;
    JsonObject g = filter["games"].add<JsonObject>();
    g["id"] = true;
    g["startTimeUTC"] = true;
    g["gameState"] = true;
    g["homeTeam"]["abbrev"] = true;
    g["homeTeam"]["score"] = true;
    g["awayTeam"]["abbrev"] = true;
    g["awayTeam"]["score"] = true;

    filter["nextStartDate"] = true;

    // This week's schedule; if nothing is left this week, next week's
    JsonDocument doc;
    // Ask for this week by date when the clock is set (NHL days run on Eastern time); "now" redirects.
    String week = "now";
    time_t t = time(nullptr);
    if (t > 1700000000) {
      char d[11];
      t -= 5 * 3600;
      strftime(d, sizeof(d), "%Y-%m-%d", gmtime(&t));
      week = d;
    }
    if (!getJson(String(API) + "/club-schedule/" + team + "/week/" + week, doc, filter)) return false;
    for (int pass = 0; pass < 2; pass++) {
      for (JsonVariantConst game : doc["games"].as<JsonArrayConst>()) {
        GameState st = parseState(game["gameState"]);
        if (st == GameState::Final) continue;
        out = GameInfo();
        out.valid = true;
        out.id = game["id"] | 0;
        out.startUtc = parseUtc(game["startTimeUTC"]);
        out.state = st;
        readTeams(game, out);
        return out.id != 0;
      }
      String next = doc["nextStartDate"] | "";
      if (pass == 1 || next.length() == 0) break;
      doc.clear();
      if (!getJson(String(API) + "/club-schedule/" + team + "/week/" + next, doc, filter)) return false;
    }
    out = GameInfo();
    return true;                                         // success, but no upcoming game
  }

  int gamesOn(const char* date, GameInfo* out, int max) override {
    JsonDocument filter;
    JsonObject g = filter["games"].add<JsonObject>();
    g["id"] = true;
    g["startTimeUTC"] = true;
    g["gameState"] = true;
    g["period"] = true;
    g["homeTeam"]["abbrev"] = true;
    g["homeTeam"]["score"] = true;
    g["awayTeam"]["abbrev"] = true;
    g["awayTeam"]["score"] = true;
    JsonDocument doc;
    // (not /score/now: that stays on the previous day until around midday Eastern)
    if (!getJson(String(API) + "/score/" + date, doc, filter)) return -1;
    int n = 0;
    for (JsonVariantConst game : doc["games"].as<JsonArrayConst>()) {
      if (n >= max) break;
      GameInfo& o = out[n];
      o = GameInfo();
      o.valid = true;
      o.id = game["id"] | 0;
      o.startUtc = parseUtc(game["startTimeUTC"]);
      o.state = parseState(game["gameState"]);
      o.period = game["period"] | 0;
      readTeams(game, o);
      if (o.id) n++;
    }
    return n;
  }

  bool refresh(GameInfo& game) override {
    if (!game.id) return false;
    JsonDocument filter;
    filter["gameState"] = true;
    filter["startTimeUTC"] = true;
    filter["homeTeam"]["abbrev"] = true;
    filter["homeTeam"]["score"] = true;
    filter["awayTeam"]["abbrev"] = true;
    filter["awayTeam"]["score"] = true;
    filter["periodDescriptor"]["number"] = true;
    filter["clock"]["inIntermission"] = true;

    JsonDocument doc;
    // The API sits behind a cache that can hold an answer for ~19 s. A unique tag on the address skips it,
    // so a goal shows up as soon as the NHL posts it (measured: ~20 s sooner). One small request per poll.
    if (!getJson(String(API) + "/gamecenter/" + game.id + "/landing?cb=" + String(millis()), doc, filter)) return false;
    GameState st = parseState(doc["gameState"]);
    if (st == GameState::Live && (doc["clock"]["inIntermission"] | false)) st = GameState::Intermission;
    game.state = st;
    game.period = doc["periodDescriptor"]["number"] | 0;
    time_t start = parseUtc(doc["startTimeUTC"]);
    if (start) game.startUtc = start;
    readTeams(doc.as<JsonVariantConst>(), game);
    return true;
  }

  void probeFeeds(const GameInfo& game, int totals[FEEDS]) override {
    for (int i = 0; i < FEEDS; i++) totals[i] = -1;
    if (!game.id) return;
    JsonDocument filter;
    filter["homeTeam"]["score"] = true;
    filter["awayTeam"]["score"] = true;
    String cb = "?cb=" + String(millis());
    String paths[2] = {"/landing" + cb, "/play-by-play" + cb};
    for (int i = 0; i < 2; i++) {
      JsonDocument doc;
      if (getJsonOnce(String(API) + "/gamecenter/" + game.id + paths[i], doc, filter))
        totals[i] = (doc["homeTeam"]["score"] | 0) + (doc["awayTeam"]["score"] | 0);
    }
    // league scoreboard for the game's (Eastern) date
    time_t et = game.startUtc - 5 * 3600;
    struct tm t; gmtime_r(&et, &t);
    char date[11]; strftime(date, sizeof(date), "%Y-%m-%d", &t);
    JsonDocument f2;
    JsonObject g = f2["games"].add<JsonObject>();
    g["id"] = true; g["homeTeam"]["score"] = true; g["awayTeam"]["score"] = true;
    JsonDocument doc;
    if (getJsonOnce(String(API) + "/score/" + date, doc, f2)) {
      for (JsonVariantConst x : doc["games"].as<JsonArrayConst>())
        if ((x["id"] | 0u) == game.id) { totals[2] = (x["homeTeam"]["score"] | 0) + (x["awayTeam"]["score"] | 0); break; }
    }
  }
};

static NhlLeague nhl;
League& activeLeague() { return nhl; }
