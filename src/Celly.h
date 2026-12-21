// Celly Light - QBall Creative - MIT licence
// The controller: switched on/off per game, goal detection, broadcast delay,
// celebrations, auto-off, and the pre-game "Watching?" phone prompt.
#pragma once
#include <Arduino.h>
#include "League.h"

// Other games watched at the same time as the main one ("Also watching").
// Their goals alert right away (no broadcast delay: they aren't the game on the TV).
enum class ExtraAlert : uint8_t { Full = 0, Flash = 1, Phone = 2 };   // horn + light (+ phone) / 3 s flash + phone / phone only
constexpr uint8_t MAX_EXTRA_GAMES = 3;
struct ExtraGame {
  GameInfo game;
  char team[4] = {0};          // side cheered for
  ExtraAlert alert = ExtraAlert::Flash;
  int celebrated = -1;         // highest score already alerted (-1 = take a baseline first)
};

namespace Celly {
  void begin();
  void loop();

  bool isOn();                         // celebrations allowed right now
  uint32_t onForGame();                // game id it's switched on for (0 = off)
  const GameInfo& game();              // armed game, else next / current game for the followed team
  String statusMessage();

  // 0 = current/next game. team = side to cheer for (nullptr = followed team).
  // Any game today works, not only the followed team's.
  bool switchOn(uint32_t gameId, const char* source, const char* team = nullptr);
  const char* team();                  // team being cheered for (followed team when off)
  void switchOff(const char* source);  // the main game only; other watched games carry on
  void switchOffAll(const char* source);  // main game and every other watched game

  // Also watching: another game today, alongside (or without) the main game
  bool watchExtra(uint32_t gameId, const char* team, ExtraAlert alert);
  void unwatchExtra(uint32_t gameId);
  uint8_t extraCount();
  const ExtraGame& extra(uint8_t i);
  void skip(uint32_t gameId);
  void followTeam(const char* code);   // set the PRIMARY team (added to favourites if needed)
  void settingsChanged();              // re-apply lights after a settings change

  void testGoal();
  bool canSync();                      // a goal was just celebrated or is waiting out the delay
  void syncToTv(bool allowWait);       // "Goal on my TV": set the broadcast delay from this moment
  void manualGoal();                   // Manual mode: celebrate now; the score feed's goal is then skipped
  void testWin();
  int sendTestNotice();                // HTTP status from ntfy
}
