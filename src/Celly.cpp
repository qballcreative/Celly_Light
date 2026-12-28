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

  // Event sync: when the light first saw each recent faceoff / whistle in the feed
  struct SeenEvent { uint8_t kind; uint32_t at; };
  constexpr uint8_t SEEN_MAX = 16;
  SeenEvent seen[SEEN_MAX];
  uint8_t seenCount = 0, seenNext = 0;
  uint32_t evGame = 0;            // game the event baseline belongs to
  uint16_t evFace = 0, evStop = 0;
  uint8_t evSyncKind = 0;
  uint32_t evSyncTap = 0;         // millis() of the tap, 0 = none pending
  constexpr uint32_t EV_WAIT_MS = 60000, EV_TOL_MS = 4000;
  constexpr int EV_PAUSE_EXTRA_S = 3;

  // Manual goals: each press celebrates now and "uses up" the next goal the score feed reports
  constexpr uint32_t MANUAL_WINDOW_MS = 120000;
  uint8_t manualPending = 0;      // presses not yet confirmed by the feed
  uint32_t manualAt = 0;          // millis() of the latest press

  uint32_t lastPoll = 0, nextPollMs = 0;
  uint32_t lastNoticeTry = 0;
  String message;

  void noteEvent(uint8_t kind) {
    seen[seenNext] = {kind, millis()};
    seenNext = (seenNext + 1) % SEEN_MAX;
    if (seenCount < SEEN_MAX) seenCount++;
  }
  void trackEvents() {
    if (evGame != current.id) { evGame = current.id; evFace = current.lastFaceoff; evStop = current.lastStoppage; seenCount = 0; return; }
    if (current.lastFaceoff > evFace) { evFace = current.lastFaceoff; noteEvent(0); }
    if (current.lastStoppage > evStop) { evStop = current.lastStoppage; noteEvent(1); }
  }
  const char* evName(uint8_t k) { return k == 0 ? "puck drop" : "whistle"; }
  void resolveEventSync() {
    if (!evSyncTap) return;
    uint32_t now = millis(), tap = evSyncTap;
    // The light can't tell if your TV is ahead of the feed or behind it. Rule:
    // an event already in the feed counts only if it sits within EV_TOL_MS of where the
    // current delay says your TV is; otherwise the match is the NEXT one (TV ahead).
    int64_t target = (int64_t)tap - (int64_t)settings.broadcastDelaySec * 1000;
    int64_t bestDist = INT64_MAX; uint32_t pastAt = 0, nextAt = 0;
    for (uint8_t i = 0; i < seenCount; i++) {
      const SeenEvent& e = seen[i];
      if (e.kind != evSyncKind) continue;
      if ((int32_t)(e.at - tap) > 0) {                         // came in after the tap
        if (!nextAt || (int32_t)(e.at - nextAt) < 0) nextAt = e.at;
        continue;
      }
      int64_t d = (int64_t)e.at - target; if (d < 0) d = -d;
      if (d <= EV_TOL_MS && d < bestDist) { bestDist = d; pastAt = e.at; }
    }
    uint32_t at = pastAt ? pastAt : nextAt;
    if (!at) {
      if (now - tap < EV_WAIT_MS) return;                      // keep waiting for the next one
      evSyncTap = 0;
      message = String("The score feed didn't show a ") + evName(evSyncKind) + " within a minute of your tap. Try again.";
      return;
    }
    evSyncTap = 0;
    int32_t diff = (int32_t)(tap - at);
    if (diff >= 0) {
      settings.broadcastDelaySec = constrain((diff + 500) / 1000, 0, (int)MAX_BROADCAST_DELAY);
      settingsSave();
      message = "Delay set to " + String(settings.broadcastDelaySec) + " s, synced to the " + evName(evSyncKind) + ".";
    } else {
      int ahead = (-diff + 500) / 1000;
      settings.broadcastDelaySec = EV_PAUSE_EXTRA_S;            // assume you pause as told: TV ends up this far behind
      settingsSave();
      message = "Your TV is " + String(ahead) + " s ahead of the score feed. Pause your stream " + String(ahead + EV_PAUSE_EXTRA_S) +
                " s, then tap again on the next " + evName(evSyncKind) + ".";
    }
  }



  constexpr uint32_t ARM_MAX_SEC = 8 * 3600;

  void persist() {
    Preferences p;
    p.begin("cellyarm", false);
    p.putUInt("armed", armedGame);
    p.putUInt("notified", notifiedGame);
    p.putUInt("skipped", skippedGame);
    p.putString("cheer", cheer);
    p.end();
  }

  void restore() {
    Preferences p;
    p.begin("cellyarm", true);
    armedGame = p.getUInt("armed", 0);
    notifiedGame = p.getUInt("notified", 0);
    skippedGame = p.getUInt("skipped", 0);
    String c = p.getString("cheer", "");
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

  uint32_t celebrationLengthMs() {
    uint32_t horn = Horns::durationMs(Celly::team());
    if (!horn) horn = DEFAULT_HORN_SAMPLES * 1000ULL / DEFAULT_HORN_RATE;   // built-in horn
    uint32_t ms = horn ? horn : settings.celebrationSec * 1000UL;
    return min<uint32_t>(ms, MAX_CELEBRATION_SEC * 1000UL);
  }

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
      return (current.state == GameState::Intermission && !evSyncTap) ? 10000 : 3000;   // every 3 s while on (each check takes ~1 s itself)
    }
    if (on && current.state == GameState::PreGame) return 3000;        // catch the opening puck drop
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
      celebratedScore = -1;
      winQueued = false;
      if (!armedGame) offAt = 0;
    }
    trackEvents();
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
    if (g.id == armedGame || g.id == skippedGame) return Due::No;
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

// ================= public =================
void Celly::begin() {
  restore();
  if (armedGame) { celebratedScore = -1; armedAt = 0; }
  leds.showIdleOrOff(isOn());
}

void Celly::loop() {
  if (!Net::online()) { runQueue(); return; }
  if (armedGame && !armedAt && Net::clockSet()) armedAt = time(nullptr);
  uint32_t now = millis();
  if (!lastPoll || now - lastPoll >= nextPollMs) {
    lastPoll = now;
    poll();
    nextPollMs = pollInterval();
  }
  resolveEventSync();
  runQueue();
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

void Celly::syncEvent(uint8_t kind) {
  if (!isOn()) { message = "Sync works while Celly Light is switched on for a game."; return; }
  evSyncKind = kind > 1 ? 0 : kind;
  evSyncTap = millis();
  nextPollMs = 0;                                   // check the feed right away
  message = String("Matching your ") + evName(evSyncKind) + " to the score feed…";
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
