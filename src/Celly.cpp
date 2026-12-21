// Celly Light - QBall Creative - MIT licence
#include "Celly.h"
#include "Config.h"
#include "Settings.h"
#include "Teams.h"
#include "Leds.h"
#include "Audio.h"
#include "Horns.h"
#include "DefaultHorn.h"
#include "Net.h"
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

namespace {
  enum class Kind : uint8_t { Goal, Win };
  struct Pending { uint32_t fireAt; Kind kind; };

  GameInfo current;
  uint32_t armedGame = 0;         // switched on for this game
  uint32_t notifiedGame = 0;      // pre-game prompt already sent
  uint32_t skippedGame = 0;
  uint32_t delayGame = 0;         // game the broadcast delay was last reset for (reset once per game, not on every switch-on)
  time_t armedAt = 0;
  int celebratedScore = -1;       // highest score already celebrated (or baseline)
  bool winQueued = false;
  uint32_t offAt = 0;             // millis() to switch off after the game (0 = not set)
  char cheer[4] = {0};            // team cheered for in the armed game (any team, not only favourites)

  Pending queue[8];
  uint8_t queued = 0;

  // "Goal on my TV" sync
  constexpr uint32_t SYNC_WINDOW_MS = 90000;
  uint32_t lastGoalAt = 0;        // millis() when the last real (not test) goal celebration started
  uint32_t syncWaitAt = 0;        // millis() of a sync tap that came before the light saw the goal

  // Manual goals: each press celebrates now and "uses up" the next goal the score feed reports
  constexpr uint32_t MANUAL_WINDOW_MS = 120000;
  uint8_t manualPending = 0;      // presses not yet confirmed by the feed
  uint32_t manualAt = 0;          // millis() of the latest press

  uint32_t lastPoll = 0, nextPollMs = 0;
  uint32_t lastNoticeTry = 0;
  String message;

  constexpr uint32_t ARM_MAX_SEC = 8 * 3600;

  // Each stream's delay is different, so a new game starts at 0 s (setting, on by default):
  // the light then goes off when the feed sees the goal, and "Goal on my TV" adds whatever the TV is behind.
  void resetDelayFor(uint32_t gameId) {
    if (!settings.zeroDelayEachGame || !gameId || gameId == delayGame) return;
    delayGame = gameId;
    if (settings.broadcastDelaySec) {
      settings.broadcastDelaySec = 0;
      settingsSave();
    }
  }

  // ---- other watched games ("Also watching") ----
  ExtraGame extras[MAX_EXTRA_GAMES];
  uint8_t extraN = 0;
  uint8_t extraNext = 0;          // round-robin: one game refreshed per check
  uint32_t extraPollAt = 0;
  struct ExtraFire { char team[4]; ExtraAlert alert; };
  ExtraFire extraWaiting[4];      // light/horn alerts waiting for the current celebration to finish
  uint8_t extraWaitingN = 0;
  constexpr uint32_t EXTRA_FLASH_MS = 3000;

  int extraIndex(uint32_t id) {
    for (uint8_t i = 0; i < extraN; i++) if (extras[i].game.id == id) return i;
    return -1;
  }

  void persist() {
    Preferences p;
    p.begin("cellyarm", false);
    p.putUInt("armed", armedGame);
    p.putUInt("notified", notifiedGame);
    p.putUInt("skipped", skippedGame);
    p.putUInt("dgame", delayGame);
    p.putString("cheer", cheer);
    p.putUChar("xn", extraN);
    for (uint8_t i = 0; i < extraN; i++) {
      char key[4] = {'x', char('0' + i), 0};
      char val[24];
      snprintf(val, sizeof(val), "%lu,%s,%u", (unsigned long)extras[i].game.id, extras[i].team, (unsigned)extras[i].alert);
      p.putString(key, val);
    }
    p.end();
  }

  void restore() {
    Preferences p;
    p.begin("cellyarm", true);
    armedGame = p.getUInt("armed", 0);
    notifiedGame = p.getUInt("notified", 0);
    skippedGame = p.getUInt("skipped", 0);
    delayGame = p.getUInt("dgame", 0);
    String c = p.getString("cheer", "");
    extraN = 0;
    uint8_t xn = min<uint8_t>(p.getUChar("xn", 0), MAX_EXTRA_GAMES);
    for (uint8_t i = 0; i < xn; i++) {
      char key[4] = {'x', char('0' + i), 0};
      String v = p.getString(key, "");
      unsigned long id = 0; char team[4] = {0}; unsigned alert = 1;
      if (sscanf(v.c_str(), "%lu,%3[A-Za-z],%u", &id, team, &alert) == 3 && id && findTeam(team)) {
        ExtraGame& x = extras[extraN++];
        x = ExtraGame();
        x.game.id = id;                          // details and score load on the first check (baseline)
        strlcpy(x.team, team, sizeof(x.team));
        x.alert = (ExtraAlert)min<unsigned>(alert, 2);
      }
    }
    p.end();
    strlcpy(cheer, c.c_str(), sizeof(cheer));
    if (!armedGame) cheer[0] = 0;
  }

  void enqueue(Kind k, uint32_t delayMs) {
    if (queued >= 8) return;
    // The TV showed this goal before the light saw it (sync tap waiting): the delay is too long, so drop it and celebrate now
    if (k == Kind::Goal && syncWaitAt && millis() - syncWaitAt <= SYNC_WINDOW_MS) {
      syncWaitAt = 0;
      settings.broadcastDelaySec = 0;
      settingsSave();
      message = "Delay set to 0 s: your TV was ahead of the score feed.";
      delayMs = 0;
    }
    queue[queued++] = {millis() + delayMs, k};
  }

  void dropLatestGoal() {
    for (int i = queued - 1; i >= 0; i--) {
      if (queue[i].kind == Kind::Goal) {
        for (int j = i + 1; j < queued; j++) queue[j - 1] = queue[j];
        queued--;
        return;
      }
    }
  }

  uint32_t celebrationLengthMs(const char* team) {
    uint32_t horn = Horns::durationMs(team);
    if (!horn) horn = DEFAULT_HORN_SAMPLES * 1000ULL / DEFAULT_HORN_RATE;   // built-in horn
    uint32_t ms = horn ? horn : settings.celebrationSec * 1000UL;
    return min<uint32_t>(ms, MAX_CELEBRATION_SEC * 1000UL);
  }
  uint32_t celebrationLengthMs() { return celebrationLengthMs(Celly::team()); }

  void celebrateGoal() {
    lastGoalAt = millis();
    uint32_t ms = celebrationLengthMs();
    leds.showIdleOrOff(Celly::isOn());
    leds.playGoal(ms);
    audio.playGoalHorn(Celly::team(), ms);
    Serial.println("[Celly] GOAL!");
  }

  void celebrateWin() {
    leds.showIdleOrOff(false);           // win ends the night: lights off afterwards
    leds.playWin(8000);
    audio.playWinHorn(Celly::team());
    Serial.println("[Celly] WIN!");
  }

  void runQueue() {
    uint32_t now = millis();
    for (uint8_t i = 0; i < queued;) {
      if ((int32_t)(now - queue[i].fireAt) >= 0) {
        Kind k = queue[i].kind;
        for (uint8_t j = i + 1; j < queued; j++) queue[j - 1] = queue[j];
        queued--;
        if (!Celly::isOn() && !settings.alwaysOn) continue;   // switched off meanwhile
        if (k == Kind::Goal) celebrateGoal(); else celebrateWin();
      } else {
        i++;
      }
    }
  }

  // ---- goal / final detection on each score update ----
  void processScore(const GameInfo& before) {
    if (!Celly::isOn()) return;
    const char* team = Celly::team();
    int score = current.scoreFor(team);
    uint32_t delayMs = settings.broadcastDelaySec * 1000UL;

    if (celebratedScore < 0) {                 // first reading after switching on: baseline
      celebratedScore = score;
    } else if (score > celebratedScore) {
      celebratedScore = score;                 // several goals between polls = one celebration
      if (manualPending && millis() - manualAt <= MANUAL_WINDOW_MS) {
        manualPending--;                       // already celebrated by hand
        message = "Score feed confirmed your goal.";
      } else {
        enqueue(Kind::Goal, delayMs);
      }
    } else if (before.valid && score < before.scoreFor(team)) {
      // Goal taken back (review): cancel it if it hasn't played yet.
      // celebratedScore stays high, so a reinstated goal isn't celebrated twice.
      dropLatestGoal();
    }

    if (current.state == GameState::Final && before.state != GameState::Final && offAt == 0) {
      bool won = current.scoreFor(team) > current.scoreAgainst(team);
      uint32_t extra = 0;
      if (won && settings.winCelebration && !winQueued) {
        winQueued = true;
        uint32_t lastGoalAt = delayMs + celebrationLengthMs();   // let the final goal finish first
        enqueue(Kind::Win, lastGoalAt);
        extra = lastGoalAt + 9000;
      }
      offAt = millis() + delayMs + extra + 60000;   // then switch off
    }
  }

  // ---- polling cadence ----
  uint32_t pollInterval() {
    time_t now = time(nullptr);
    bool on = Celly::isOn();
    if (!current.valid) return leagueError.length() ? 30000UL : 10 * 60000UL;   // a failed lookup retries soon
    if (current.live()) {
      if (!on) return 60000;
      return current.state == GameState::Intermission ? 30000 : 3000;   // every 3 s while on (each check takes ~1 s itself)
    }
    if (current.state == GameState::Final) return on ? 15000 : 10 * 60000UL;
    if (Net::clockSet() && current.startUtc && current.startUtc - now < 30 * 60) return on ? 15000 : 60000;
    return 10 * 60000UL;
  }

  void poll() {
    GameInfo before = current;
    bool ok;
    if (current.valid && current.id && (current.live() || current.state == GameState::PreGame ||
        armedGame == current.id)) {           // the armed game is followed whatever its state
      ok = activeLeague().refresh(current);
    } else {
      GameInfo next;
      ok = activeLeague().findNextGame(settings.follow, next);
      if (ok) {
        current = next;
        if (current.valid && current.state != GameState::Scheduled) ok = activeLeague().refresh(current);
      }
    }
    if (!ok) return;
    if (before.id != current.id) {           // a different game: fresh baseline
      if (settings.alwaysOn && current.valid) resetDelayFor(current.id);
      celebratedScore = -1;
      winQueued = false;
      if (!armedGame) offAt = 0;
    }
    processScore(before.id == current.id ? before : current);
    // Finished and switched off: look for the next game
    if (current.state == GameState::Final && armedGame != current.id) {
      GameInfo next;
      if (activeLeague().findNextGame(settings.follow, next) && next.valid) current = next;
    }
  }

  // ---- auto-off ----
  void manageAutoOff() {
    if (!armedGame) return;
    if (offAt && (int32_t)(millis() - offAt) >= 0 && queued == 0 && !leds.celebrating()) {
      Celly::switchOff("game over");
      return;
    }
    if (armedAt && Net::clockSet() && time(nullptr) - armedAt > (time_t)ARM_MAX_SEC) Celly::switchOff("timeout");
  }

  // ---- pre-game prompt (ntfy) ----
  int postNtfy(const String& title, const String& body, const String& actions, const char* tags) {
    if (!Net::online() || strlen(settings.ntfyTopic) == 0) return -1;
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(client, String(NTFY_SERVER) + "/" + settings.ntfyTopic)) return -2;
    http.addHeader("Title", title);
    http.addHeader("Priority", "high");
    http.addHeader("Tags", tags);
    http.addHeader("Click", "http://" + Net::ip() + "/");
    if (actions.length()) http.addHeader("Actions", actions);
    int code = http.POST(body);
    http.end();
    return code;
  }

  // Send the "Watching?" prompt for one game, from the point of view of `team`.
  bool sendPrompt(const GameInfo& g, const char* team) {
    time_t now = time(nullptr);
    String title = String(team) + (g.isHome(team) ? " vs " : " @ ") + g.opponent(team);
    long mins = (long)(g.startUtc - now) / 60;
    String body = mins > 0 ? "Puck drop in " + String(mins) + " min. Watching? Turn on Celly Light for this game."
                           : String("Game's on. Watching? Turn on Celly Light.");
    String base = "http://" + Net::ip() + "/api/game";
    const char* opp = g.opponent(team);
    String on = base + "?on=" + String(g.id);
    String actions = isFavorite(opp)           // both teams are favourites: ask which side
        ? "http, Cheer " + String(team) + ", " + on + "&team=" + team + ", method=POST, clear=true; "
          "http, Cheer " + String(opp) + ", " + on + "&team=" + opp + ", method=POST, clear=true; "
        : "http, Turn On, " + on + "&team=" + team + ", method=POST, clear=true; ";
    actions += "http, Skip, " + base + "?skip=" + String(g.id) + ", method=POST, clear=true";
    int code = postNtfy(title, body, actions, "rotating_light,ice_hockey");
    bool ok = code >= 200 && code < 300;
    message = ok ? "Pre-game prompt sent." : "Prompt failed (" + String(code) + ").";
    return ok;
  }

  // Is it time to prompt for this game? (also marks long-past games as handled)
  enum class Due : uint8_t { No, Yes, Expired };
  Due promptDue(const GameInfo& g) {
    if (!g.valid || !g.id || g.state == GameState::Final) return Due::No;
    if (g.id == armedGame || g.id == skippedGame || extraIndex(g.id) >= 0) return Due::No;
    time_t now = time(nullptr);
    if (now < g.startUtc - (time_t)settings.notifyLeadMin * 60) return Due::No;
    if (now > g.startUtc + 3 * 3600) return Due::Expired;
    return Due::Yes;
  }

  // Primary team's game
  void checkPregamePrompt() {
    if (settings.alwaysOn || !Net::online() || !Net::clockSet() || !current.valid) return;
    if (millis() - lastNoticeTry < 30000 && lastNoticeTry) return;
    lastNoticeTry = millis();
    if (current.id == notifiedGame) return;
    Due due = promptDue(current);
    if (due == Due::Expired) { notifiedGame = current.id; persist(); return; }
    if (due != Due::Yes) return;
    if (sendPrompt(current, settings.follow)) { notifiedGame = current.id; persist(); }
  }

  // Other favourites with prompts turned on: one league-wide day list covers them all.
  GameInfo favGames[16];
  int favGameCount = 0;
  uint32_t favListAt = 0, favTryAt = 0;
  uint32_t favNotified[8] = {0};
  uint8_t favNotifiedNext = 0;

  bool favWasNotified(uint32_t id) {
    for (uint32_t n : favNotified) if (n == id) return true;
    return false;
  }
  void favMarkNotified(uint32_t id) {
    favNotified[favNotifiedNext] = id;
    favNotifiedNext = (favNotifiedNext + 1) % 8;
  }

  void checkFavoritePrompts() {
    if (!settings.promptCount || settings.alwaysOn || armedGame) return;   // not while watching a game
    if (!Net::online() || !Net::clockSet()) return;
    if (favTryAt && millis() - favTryAt < 30000) return;
    favTryAt = millis();
    if (!favListAt || millis() - favListAt > 10 * 60000UL) {             // refresh the day's list every 10 min
      char date[11];
      time_t t = time(nullptr) - 5 * 3600;                                // NHL days run on Eastern time
      strftime(date, sizeof(date), "%Y-%m-%d", gmtime(&t));
      int n = activeLeague().gamesOn(date, favGames, 16);
      if (n < 0) return;
      favGameCount = n;
      favListAt = millis();
    }
    for (int i = 0; i < favGameCount; i++) {
      const GameInfo& g = favGames[i];
      if (g.isHome(settings.follow) || !strcasecmp(g.away, settings.follow)) continue;  // primary handles it
      const char* team = promptsFor(g.home) ? g.home : promptsFor(g.away) ? g.away : nullptr;
      if (!team || favWasNotified(g.id)) continue;
      Due due = promptDue(g);
      if (due == Due::Expired) { favMarkNotified(g.id); continue; }
      if (due != Due::Yes) continue;
      if (sendPrompt(g, team)) favMarkNotified(g.id);
      return;                                                             // one prompt per check
    }
  }
}

// ---- other watched games ----
namespace {
  void fireExtra(const ExtraFire& f) {
    const Team* t = findTeam(f.team);
    uint32_t a = t ? t->primary : 0xFF0000, b = t ? t->secondary : a;
    if (f.alert == ExtraAlert::Full) {
      uint32_t ms = celebrationLengthMs(f.team);
      leds.playGoalIn(ms, a, b);
      audio.playGoalHorn(f.team, ms);
    } else if (f.alert == ExtraAlert::Flash) {
      leds.playGoalIn(EXTRA_FLASH_MS, a, b);
    }
    Serial.printf("[Celly] other-game goal: %s\n", f.team);
  }

  // A light/horn alert waits while anything else is celebrating: the main game always comes first.
  void runExtraQueue() {
    if (!extraWaitingN || leds.celebrating() || audio.playing()) return;
    for (uint8_t i = 0; i < queued; i++)                     // main-game goal about to play: let it go first
      if (queue[i].kind == Kind::Goal && (int32_t)(queue[i].fireAt - millis()) < 1000) return;
    ExtraFire f = extraWaiting[0];
    for (uint8_t j = 1; j < extraWaitingN; j++) extraWaiting[j - 1] = extraWaiting[j];
    extraWaitingN--;
    fireExtra(f);
  }

  void extraGoal(const ExtraGame& x) {
    const GameInfo& g = x.game;
    String title = String(x.team) + " goal!";
    String body = String(g.away) + " " + g.awayScore + " - " + g.homeScore + " " + g.home +
                  (g.state == GameState::Live && g.period ? " · P" + String(g.period) : String(""));
    postNtfy(title, body, "", "ice_hockey");                 // phone alert for every mode (if a topic is set)
    message = title + " " + body;
    if (x.alert != ExtraAlert::Phone && extraWaitingN < 4) {
      ExtraFire& f = extraWaiting[extraWaitingN++];
      strlcpy(f.team, x.team, sizeof(f.team));
      f.alert = x.alert;
    }
  }

  void removeExtraAt(uint8_t i) {
    for (uint8_t j = i + 1; j < extraN; j++) extras[j - 1] = extras[j];
    extraN--;
    if (extraNext > i) extraNext--;
  }

  uint32_t extraInterval() {
    time_t now = time(nullptr);
    bool live = false, soon = false;
    for (uint8_t i = 0; i < extraN; i++) {
      const GameInfo& g = extras[i].game;
      if (!g.valid || g.live()) live = true;                  // not loaded yet: check soon
      else if (!g.startUtc || g.startUtc - now < 30 * 60) soon = true;
    }
    return live ? 4000 : soon ? 30000 : 5 * 60000UL;         // live: each game every ~4 s x games watched
  }

  void pollExtras() {
    if (!extraN) return;
    if (extraPollAt && millis() - extraPollAt < extraInterval()) return;
    extraPollAt = millis();
    if (extraNext >= extraN) extraNext = 0;
    uint8_t i = extraNext++;
    ExtraGame& x = extras[i];
    if (!activeLeague().refresh(x.game) || !x.game.home[0]) return;
    x.game.valid = true;
    int score = x.game.scoreFor(x.team);
    if (x.celebrated < 0) x.celebrated = score;              // first reading: baseline
    else if (score > x.celebrated) {                         // several goals between checks = one alert
      x.celebrated = score;
      extraGoal(x);
    }                                                        // a score going down (review) is ignored
    if (x.game.state == GameState::Final) {
      Serial.printf("[Celly] stopped watching game %lu (final)\n", (unsigned long)x.game.id);
      removeExtraAt(i);
      persist();
    }
  }
}

// ================= public =================
void Celly::begin() {
  restore();
  extraPollAt = 0;
  if (armedGame) { celebratedScore = -1; armedAt = 0; }
  leds.showIdleOrOff(isOn());
}

void Celly::loop() {
  if (!Net::online()) { runQueue(); runExtraQueue(); return; }
  if (armedGame && !armedAt && Net::clockSet()) armedAt = time(nullptr);
  uint32_t now = millis();
  if (!lastPoll || now - lastPoll >= nextPollMs) {
    lastPoll = now;
    poll();
    nextPollMs = pollInterval();
  }
  runQueue();
  pollExtras();
  runExtraQueue();
  manageAutoOff();
  checkPregamePrompt();
  checkFavoritePrompts();
}

bool Celly::isOn() {
  if (settings.alwaysOn) return true;
  return armedGame != 0 && (!current.valid || current.id == armedGame || current.id == 0);
}

uint32_t Celly::onForGame() { return armedGame; }
const GameInfo& Celly::game() { return current; }
String Celly::statusMessage() { return message; }

const char* Celly::team() {
  return (armedGame && cheer[0]) ? cheer : settings.follow;
}

bool Celly::switchOn(uint32_t gameId, const char* source, const char* team) {
  if (!gameId && current.valid && current.state == GameState::Final) {
    GameInfo next;                         // that game is over: find the next one first
    if (activeLeague().findNextGame(settings.follow, next)) current = next;
  }
  if (!gameId) gameId = (current.valid && current.state != GameState::Final) ? current.id : 0;
  if (!gameId) { message = "No upcoming game found yet."; return false; }

  GameInfo g = current;
  if (!g.valid || g.id != gameId) {        // a game picked from today's list
    g = GameInfo();
    g.id = gameId;
    if (!activeLeague().refresh(g) || !g.home[0]) { message = "Couldn't load that game."; return false; }
    g.valid = true;
  }
  if (g.state == GameState::Final) { message = "That game is over."; return false; }

  // Which side: the one asked for, else the followed team if it's playing
  const char* side = nullptr;
  if (team && team[0]) {
    if (!strcasecmp(team, g.home)) side = g.home;
    else if (!strcasecmp(team, g.away)) side = g.away;
    else { message = "That team isn't in this game."; return false; }
  } else if (!strcasecmp(settings.follow, g.home) || !strcasecmp(settings.follow, g.away)) {
    side = settings.follow;
  } else { message = "Pick a team to cheer for."; return false; }

  if (armedGame && armedGame != gameId) switchOff("another game");
  int xi = extraIndex(gameId);
  if (xi >= 0) removeExtraAt(xi);          // was an "also watching" game: now the main one
  resetDelayFor(gameId);
  current = g;
  strlcpy(cheer, side, sizeof(cheer));
  armedGame = gameId;
  armedAt = Net::clockSet() ? time(nullptr) : 0;
  celebratedScore = current.live() ? current.scoreFor(cheer) : -1;
  winQueued = false;
  offAt = 0;
  queued = 0;
  if (skippedGame == gameId) skippedGame = 0;
  notifiedGame = gameId;                   // already watching: no "Watching?" prompt for it later
  if (!favWasNotified(gameId)) favMarkNotified(gameId);
  persist();
  leds.applySettings();                    // team colours follow the side you cheer for
  leds.showIdleOrOff(true);
  nextPollMs = 0;                          // poll right away
  message = String("On. Cheering for ") + cheer + ".";
  Serial.printf("[Celly] ON for game %lu, cheering %s (%s)\n", (unsigned long)gameId, cheer, source);
  return true;
}

void Celly::switchOff(const char* source) {
  armedGame = 0;
  armedAt = 0;
  queued = 0;
  offAt = 0;
  winQueued = false;
  celebratedScore = -1;
  bool otherGame = cheer[0] && current.valid && strcasecmp(current.home, settings.follow) &&
                   strcasecmp(current.away, settings.follow);
  cheer[0] = 0;
  if (otherGame) current = GameInfo();     // back to the followed team's schedule
  persist();
  leds.applySettings();
  nextPollMs = 0;                          // look up the next game right away
  audio.stop();
  leds.stop(settings.alwaysOn);
  message = "Off.";
  Serial.printf("[Celly] OFF (%s)\n", source);
}

void Celly::skip(uint32_t gameId) {
  skippedGame = gameId ? gameId : current.id;
  if (armedGame && armedGame == skippedGame) switchOff("skipped");
  persist();
  message = "Skipped. Staying off.";
}

void Celly::followTeam(const char* code) {
  const Team* t = findTeam(code);
  if (!t || !strcmp(settings.follow, t->code)) return;
  if (!isFavorite(t->code) && !addFavorite(t->code)) { message = "Favourites are full. Remove one first."; return; }
  if (armedGame) switchOff("team changed");
  strcpy(settings.follow, t->code);
  prunePrompts();                          // the primary team always prompts; no duplicate entry
  settingsSave();
  current = GameInfo();
  notifiedGame = skippedGame = 0;
  persist();
  nextPollMs = 0;
  leds.showIdleOrOff(isOn());
}

void Celly::settingsChanged() {
  leds.applySettings();
  leds.showIdleOrOff(isOn());
}

// "Goal on my TV": line the broadcast delay up with what the viewer sees.
bool Celly::canSync() {
  if (!isOn()) return false;
  uint32_t now = millis();
  if (lastGoalAt && now - lastGoalAt <= SYNC_WINDOW_MS) return true;
  for (uint8_t i = 0; i < queued; i++) if (queue[i].kind == Kind::Goal) return true;
  return false;
}

void Celly::syncToTv(bool allowWait) {
  if (!isOn()) { message = "Sync works while Celly Light is switched on for a game."; return; }
  uint32_t now = millis();
  int oldDelay = settings.broadcastDelaySec;
  // 1) The light already celebrated: add the gap between its celebration and the TV
  if (lastGoalAt && now - lastGoalAt <= SYNC_WINDOW_MS) {
    int add = (int)((now - lastGoalAt + 500) / 1000);
    settings.broadcastDelaySec = constrain(oldDelay + add, 0, (int)MAX_BROADCAST_DELAY);
    lastGoalAt = 0;
    settingsSave();
    message = "Delay set to " + String(settings.broadcastDelaySec) + " s (the light was " + String(add) + " s ahead of your TV).";
    return;
  }
  // 2) The light has the goal but is still waiting out the delay: the delay is too long
  for (uint8_t i = 0; i < queued; i++) {
    if (queue[i].kind != Kind::Goal) continue;
    uint32_t seenAt = queue[i].fireAt - oldDelay * 1000UL;     // when the light learned of the goal
    int d = (int32_t)(now - seenAt) > 0 ? (int)((now - seenAt + 500) / 1000) : 0;
    settings.broadcastDelaySec = constrain(d, 0, (int)MAX_BROADCAST_DELAY);
    queue[i].fireAt = now;                                     // celebrate now, with the TV
    settingsSave();
    message = "Delay set to " + String(settings.broadcastDelaySec) + " s.";
    return;
  }
  // 3) No goal yet: the TV is ahead of the score feed. Wait up to 90 s for the light to see it.
  if (allowWait) {
    syncWaitAt = now;
    message = "Waiting for the score feed to show the goal…";
  }
}

void Celly::manualGoal() {
  if (!isOn()) { testGoal(); return; }          // switched off: same as a test
  uint32_t now = millis();
  if (manualPending && now - manualAt > MANUAL_WINDOW_MS) manualPending = 0;   // old unconfirmed press (called back)
  if (manualPending < 5) manualPending++;
  manualAt = now;
  celebrateGoal();
  message = "Goal! Waiting for the score feed to confirm it.";
}

void Celly::testGoal() {
  uint32_t ms = celebrationLengthMs();
  leds.playGoal(ms);
  audio.playGoalHorn(team(), ms);
}

void Celly::testWin() {
  leds.playWin(8000);
  audio.playWinHorn(team());
}

int Celly::sendTestNotice() {
  int code = postNtfy("Celly Light test", "Notifications work. Tap to open the control page.", "", "white_check_mark");
  if (code >= 200 && code < 300) message = "Test notification sent to topic " + String(settings.ntfyTopic) + ".";
  else if (code == -1) message = "Test failed: not online, or no topic set.";
  else if (code == -2) message = "Test failed: couldn't start the connection to ntfy.sh.";
  else if (code < 0) message = "Test failed: " + HTTPClient::errorToString(code) + " (" + String(code) + ").";
  else message = "Test failed: ntfy.sh answered HTTP " + String(code) + ".";
  Serial.printf("[Celly] test notice -> %d\n", code);
  return code;
}

// ---- Also watching ----
bool Celly::watchExtra(uint32_t gameId, const char* team, ExtraAlert alert) {
  if (!gameId) { message = "Pick a game."; return false; }
  if (gameId == armedGame) { message = "That's already your main game."; return false; }
  if ((uint8_t)alert > 2) alert = ExtraAlert::Flash;
  int xi = extraIndex(gameId);
  GameInfo g;
  if (xi >= 0) g = extras[xi].game;
  else {
    if (extraN >= MAX_EXTRA_GAMES) { message = "You're already watching " + String(MAX_EXTRA_GAMES) + " other games. Remove one first."; return false; }
    g.id = gameId;
    if (!activeLeague().refresh(g) || !g.home[0]) { message = "Couldn't load that game."; return false; }
    g.valid = true;
    if (g.state == GameState::Final) { message = "That game is over."; return false; }
  }
  const char* side = nullptr;
  if (team && !strcasecmp(team, g.home)) side = g.home;
  else if (team && !strcasecmp(team, g.away)) side = g.away;
  else { message = "Pick a team in that game."; return false; }

  if (xi < 0) {
    xi = extraN++;
    extras[xi] = ExtraGame();
    extras[xi].game = g;
    extras[xi].celebrated = g.live() ? g.scoreFor(side) : -1;
  } else if (strcasecmp(extras[xi].team, side)) {
    extras[xi].celebrated = extras[xi].game.live() ? extras[xi].game.scoreFor(side) : -1;   // switched sides
  }
  strlcpy(extras[xi].team, side, sizeof(extras[xi].team));
  extras[xi].alert = alert;
  if (!favWasNotified(gameId)) favMarkNotified(gameId);    // no "Watching?" prompt for it later
  if (skippedGame == gameId) skippedGame = 0;
  persist();
  extraPollAt = 0;                                           // check right away
  static const char* how[] = {"horn + light", "quick flash + phone", "phone only"};
  message = String("Also watching ") + g.away + " @ " + g.home + " for " + side + " (" + how[(uint8_t)alert] + ").";
  Serial.printf("[Celly] also watching game %lu for %s, alert %u\n", (unsigned long)gameId, side, (unsigned)alert);
  return true;
}

void Celly::unwatchExtra(uint32_t gameId) {
  int xi = extraIndex(gameId);
  if (xi < 0) return;
  removeExtraAt(xi);
  persist();
  message = "Stopped watching that game.";
}

uint8_t Celly::extraCount() { return extraN; }
const ExtraGame& Celly::extra(uint8_t i) { return extras[i < extraN ? i : 0]; }

void Celly::switchOffAll(const char* source) {
  extraN = 0;
  extraNext = 0;
  extraWaitingN = 0;
  switchOff(source);                       // persists the empty list too
}
