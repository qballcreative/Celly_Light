#include "Arduino.h"
#include "Settings.h"
#include "Leds.h"
#include "Celly.h"
#include <cstdio>
extern char g_hornTeam[4]; extern GameInfo g_day[8]; extern int g_dayCount;
extern uint32_t g_ms; extern int g_goalHorns, g_winHorns, g_posts; extern GameInfo g_game; extern bool g_hasGame;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("  PASS  %s\n", msg); else { printf("  FAIL  %s\n", msg); fails++; } } while(0)

void run(uint32_t ms) { uint32_t end = g_ms + ms; while (g_ms < end) { Celly::loop(); leds.update(); g_ms += 50; } }
void setScore(int edm, int opp) { g_game.homeScore = edm; g_game.awayScore = opp; }
void newGame(uint32_t id, GameState st) {
  g_game = GameInfo(); g_game.valid = true; g_game.id = id; strcpy(g_game.home, "EDM"); strcpy(g_game.away, "CGY");
  g_game.startUtc = time(nullptr) + 20 * 60; g_game.state = st; }
void reset() { g_goalHorns = g_winHorns = g_posts = 0; }

int main() {
  settingsLoad();                       // defaults: follow EDM, delay 0, win on
  settings.broadcastDelaySec = 30;
  settings.zeroDelayEachGame = false;   // scenarios A-K use a fixed 30 s delay
  Celly::begin();

  printf("Scenario A: switched on before the game, win\n");
  newGame(1001, GameState::Scheduled); reset();
  run(60000);
  CHECK(g_posts == 1, "pre-game prompt sent once (20 min before, lead 30)");
  run(120000);
  CHECK(g_posts == 1, "prompt not repeated");
  Celly::switchOn(1001, "test");
  CHECK(Celly::isOn(), "switched on");
  g_game.state = GameState::Live; setScore(0, 0); run(20000);
  setScore(1, 0); run(20000);
  CHECK(g_goalHorns == 0, "goal waits for the 30 s broadcast delay");
  run(15000);
  CHECK(g_goalHorns == 1, "goal celebrated after the delay");
  setScore(1, 1); run(60000);
  CHECK(g_goalHorns == 1, "opponent goal ignored");
  setScore(3, 1); run(60000);
  CHECK(g_goalHorns == 2, "two goals between checks = one celebration");
  setScore(4, 1); run(10000); setScore(3, 1); run(60000);
  CHECK(g_goalHorns == 2, "goal overturned before the delay ended: cancelled");
  setScore(4, 1); run(60000);
  CHECK(g_goalHorns == 2, "reinstated goal not celebrated (already counted)");
  setScore(5, 1); run(60000);
  CHECK(g_goalHorns == 3, "next real goal celebrated");
  g_game.state = GameState::Final; run(60000);
  CHECK(g_winHorns == 1, "win celebration played");
  run(300000);
  CHECK(!Celly::isOn() && Celly::onForGame() == 0, "switched itself off after the game");

  printf("Scenario B: not switched on\n");
  newGame(1002, GameState::Live); setScore(0, 0); reset();
  run(120000); setScore(2, 0); run(180000);
  CHECK(g_goalHorns == 0, "no celebration when off");

  printf("Scenario C: switched on mid-game at 2-0\n");
  reset(); Celly::switchOn(0, "test");
  run(60000);
  CHECK(g_goalHorns == 0, "existing goals not celebrated");
  setScore(3, 0); run(60000);
  CHECK(g_goalHorns == 1, "new goal celebrated");

  printf("Scenario D: loss\n");
  setScore(3, 5); g_game.state = GameState::Final; reset(); run(400000);
  CHECK(g_winHorns == 0, "no win celebration on a loss");
  CHECK(!Celly::isOn(), "switched off after the loss");

  printf("Scenario E: win celebration turned off\n");
  settings.winCelebration = false;
  newGame(1003, GameState::Live); setScore(0, 0); reset(); Celly::switchOn(1003, "test");
  run(20000); setScore(1, 0); run(60000); g_game.state = GameState::Final; run(400000);
  CHECK(g_goalHorns == 1 && g_winHorns == 0, "goal yes, win no");
  settings.winCelebration = true;

  printf("Scenario F: switched off mid-game\n");
  newGame(1004, GameState::Live); setScore(0, 0); reset(); Celly::switchOn(1004, "test");
  run(20000); setScore(1, 0); run(5000); Celly::switchOff("test"); run(60000);
  CHECK(g_goalHorns == 0, "pending goal dropped when switched off");

  printf("Scenario G: always-on, next game baseline\n");
  g_game.state = GameState::Final; run(30000);                     // game 1004 ends first
  settings.alwaysOn = true; settings.broadcastDelaySec = 0;
  newGame(1005, GameState::Live); setScore(4, 0); reset(); run(30000);
  CHECK(g_goalHorns == 0, "existing score not celebrated");
  g_game.state = GameState::Final; run(30000);
  newGame(1006, GameState::Live); setScore(0, 0); run(700000);   // finds next game
  setScore(1, 0); run(30000);
  CHECK(g_goalHorns == 1, "first goal of the next game celebrated");

  printf("Scenario H: any game today, cheering for a non-favourite\n");
  settings.alwaysOn = false; settings.broadcastDelaySec = 0;
  g_game.state = GameState::Final; run(30000);
  g_game = GameInfo(); g_game.valid = true; g_game.id = 2001; strcpy(g_game.home, "TOR"); strcpy(g_game.away, "BOS");
  g_game.state = GameState::Live; reset();
  CHECK(!Celly::switchOn(2001, "test"), "refuses without a side when the followed team isn't playing");
  CHECK(Celly::switchOn(2001, "test", "BOS"), "switched on for BOS @ TOR");
  CHECK(!strcmp(Celly::team(), "BOS"), "cheering team is BOS");
  run(10000); g_game.homeScore = 1; run(10000);
  CHECK(g_goalHorns == 0, "TOR goal not celebrated");
  g_game.awayScore = 1; run(20000);
  CHECK(g_goalHorns == 1 && !strcmp(g_hornTeam, "BOS"), "BOS goal celebrated with BOS horn");
  g_game.awayScore = 2; g_game.state = GameState::Final; run(200000);
  CHECK(g_winHorns == 1, "BOS win celebrated");
  CHECK(Celly::onForGame() == 0, "auto-off after the game");
  CHECK(!strcmp(Celly::team(), "EDM"), "back to following EDM");

  printf("Scenario I: favourite's game, cheering for the other side\n");
  newGame(2002, GameState::Live); setScore(0, 0); reset();
  CHECK(!Celly::switchOn(2002, "test", "VAN"), "rejects a team not in the game");
  CHECK(Celly::switchOn(2002, "test", "cgy"), "cheering CGY (any case)");
  run(10000); setScore(1, 0); run(10000);
  CHECK(g_goalHorns == 0, "EDM goal not celebrated");
  setScore(1, 1); run(20000);
  CHECK(g_goalHorns == 1 && !strcmp(g_hornTeam, "CGY"), "CGY goal celebrated");
  Celly::switchOff("test");
  CHECK(!strcmp(Celly::team(), "EDM"), "switch off returns to EDM");

  printf("Scenario J: prompts for other favourites\n");
  newGame(3000, GameState::Scheduled); g_game.startUtc = time(nullptr) + 5 * 3600;   // primary EDM plays much later
  addFavorite("TOR"); addFavorite("VAN"); setPromptFor("TOR", true);
  CHECK(promptsFor("TOR") && !promptsFor("VAN"), "TOR prompts on, VAN off");
  setPromptFor("EDM", true);
  CHECK(!promptsFor("EDM"), "primary isn't added to the extra prompt list");
  auto mk = [](int i, uint32_t id, const char* away, const char* home, int minsAway) {
    g_day[i] = GameInfo(); g_day[i].valid = true; g_day[i].id = id; strcpy(g_day[i].away, away); strcpy(g_day[i].home, home);
    g_day[i].state = GameState::Scheduled; g_day[i].startUtc = time(nullptr) + minsAway * 60; };
  mk(0, 3001, "BOS", "TOR", 20); mk(1, 3002, "VAN", "SEA", 20); mk(2, 3003, "TOR", "EDM", 20); g_dayCount = 3;
  reset(); run(700000);
  CHECK(g_posts == 1, "one prompt: TOR game only (VAN off; EDM game is the primary's)");
  run(700000);
  CHECK(g_posts == 1, "not repeated");
  CHECK(Celly::switchOn(3001, "ntfy", "TOR"), "Turn On from the TOR prompt works");
  CHECK(!strcmp(Celly::team(), "TOR"), "cheering TOR");
  Celly::switchOff("test");
  CHECK(!strcmp(Celly::team(), "EDM"), "back to primary EDM");
  Celly::followTeam("MTL");
  CHECK(!strcmp(settings.follow, "MTL") && isFavorite("MTL"), "primary changed to a new team, added to favourites");

  printf("Scenario K: also watching other games\n");
  Celly::followTeam("EDM");
  settings.broadcastDelaySec = 30;
  newGame(4000, GameState::Live); setScore(0, 0);
  mk(0, 4001, "BOS", "TOR", -30); g_day[0].state = GameState::Live; g_day[0].homeScore = 1;   // TOR leads 1-0 already
  mk(1, 4002, "VAN", "SEA", -10); g_day[1].state = GameState::Live;
  mk(2, 4003, "NYR", "NJD", -10); g_day[2].state = GameState::Live;
  mk(3, 4004, "DAL", "STL", -10); g_day[3].state = GameState::Live;
  mk(4, 4005, "ANA", "LAK", -10); g_day[4].state = GameState::Final;
  g_dayCount = 5;
  reset();
  CHECK(Celly::switchOn(4000, "test"), "main game on: EDM");
  CHECK(!Celly::watchExtra(4000, "EDM", ExtraAlert::Flash), "can't add the main game as an extra");
  CHECK(Celly::watchExtra(4001, "TOR", ExtraAlert::Full), "also watching BOS @ TOR for TOR (horn + light)");
  CHECK(Celly::watchExtra(4002, "VAN", ExtraAlert::Phone), "also watching VAN @ SEA (phone only)");
  CHECK(!Celly::watchExtra(4005, "LAK", ExtraAlert::Flash), "finished game refused");
  CHECK(!Celly::watchExtra(4003, "BOS", ExtraAlert::Flash), "team not in the game refused");
  CHECK(Celly::watchExtra(4003, "NJD", ExtraAlert::Flash), "third extra game");
  CHECK(!Celly::watchExtra(4004, "DAL", ExtraAlert::Flash), "a fourth is refused (max 3)");
  CHECK(Celly::extraCount() == 3, "three extra games");
  run(30000);
  CHECK(g_goalHorns == 0 && g_posts == 0, "existing TOR goal not alerted (baseline)");
  g_day[0].homeScore = 2; run(15000);
  CHECK(g_goalHorns == 1 && !strcmp(g_hornTeam, "TOR") && g_posts == 1, "TOR goal: horn right away (no broadcast delay) + phone");
  CHECK(Celly::isOn() && Celly::onForGame() == 4000, "main game still on");
  g_day[0].awayScore = 1; run(15000);
  CHECK(g_goalHorns == 1 && g_posts == 1, "BOS goal ignored");
  g_day[1].awayScore = 1; run(15000);
  CHECK(g_goalHorns == 1 && g_posts == 2, "VAN goal: phone alert only, no horn");
  g_day[2].homeScore = 1; run(15000);
  CHECK(g_goalHorns == 1 && g_posts == 3, "NJD goal: flash + phone, no horn");
  setScore(1, 0); run(1000); run(31000);
  CHECK(g_goalHorns == 2 && !strcmp(g_hornTeam, "EDM"), "main game goal still waits for its delay and plays");
  g_day[1].awayScore = 0; run(15000); g_day[1].awayScore = 1; run(15000);
  CHECK(g_posts == 3, "VAN goal overturned and reinstated: no second alert");
  CHECK(Celly::watchExtra(4001, "TOR", ExtraAlert::Phone), "change TOR to phone only");
  g_day[0].homeScore = 3; run(15000);
  CHECK(g_goalHorns == 2 && g_posts == 4, "TOR goal now phone only");
  g_day[0].state = GameState::Final; run(15000);
  CHECK(Celly::extraCount() == 2, "finished extra game dropped");
  Celly::unwatchExtra(4002);
  CHECK(Celly::extraCount() == 1, "removed VAN @ SEA");
  CHECK(Celly::switchOn(4003, "test", "NJD"), "make the NJD game the main game");
  CHECK(Celly::extraCount() == 0 && Celly::onForGame() == 4003, "promoted: no longer an extra");
  Celly::watchExtra(4002, "VAN", ExtraAlert::Flash);
  Celly::switchOff("test");
  CHECK(Celly::extraCount() == 1, "main switched off: other game keeps going");
  Celly::switchOn(4000, "test");
  Celly::switchOffAll("test");
  CHECK(Celly::extraCount() == 0 && !Celly::isOn(), "turn off everything");

  printf("Scenario L: delay starts at 0 each game, Goal on my TV sets it\n");
  settings.zeroDelayEachGame = true; settings.broadcastDelaySec = 45;
  newGame(5000, GameState::Live); setScore(0, 0); reset();
  Celly::switchOn(5000, "test");
  CHECK(settings.broadcastDelaySec == 0, "new game: delay reset to 0");
  run(5000); setScore(1, 0); run(5000);
  CHECK(g_goalHorns == 1, "goal goes off as soon as the feed has it");
  run(17000); Celly::syncToTv(true);
  CHECK(settings.broadcastDelaySec >= 17 && settings.broadcastDelaySec <= 23, "Goal on my TV ~20 s later sets the delay to ~20 s");
  Celly::switchOff("test"); Celly::switchOn(5000, "test");
  CHECK(settings.broadcastDelaySec >= 17, "switching the same game back on keeps the tuned delay");
  Celly::switchOff("test");
  newGame(5001, GameState::Scheduled); Celly::switchOn(5001, "test");
  CHECK(settings.broadcastDelaySec == 0, "next game starts at 0 again");
  Celly::switchOff("test");
  settings.zeroDelayEachGame = false; settings.broadcastDelaySec = 40;
  newGame(5002, GameState::Scheduled); Celly::switchOn(5002, "test");
  CHECK(settings.broadcastDelaySec == 40, "setting off: fixed delay kept");
  Celly::switchOff("test");

  printf("\n%s (%d failure%s)\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED", fails, fails == 1 ? "" : "s");
  return fails;
}
