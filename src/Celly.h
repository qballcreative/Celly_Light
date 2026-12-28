// Celly Light - QBall Creative - MIT licence
// The controller: switched on/off per game, goal detection, broadcast delay,
// celebrations, auto-off, and the pre-game "Watching?" phone prompt.
#pragma once
#include <Arduino.h>
#include "League.h"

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
  void switchOff(const char* source);
  void skip(uint32_t gameId);
  void followTeam(const char* code);   // set the PRIMARY team (added to favourites if needed)
  void settingsChanged();              // re-apply lights after a settings change

  void testGoal();
  bool canSync();                      // a goal was just celebrated or is waiting out the delay
  void syncToTv(bool allowWait);       // "Goal on my TV": set the broadcast delay from this moment
  void syncEvent(uint8_t kind);        // "I just saw it": 0 = puck drop (faceoff), 1 = whistle
  void manualGoal();                   // Manual mode: celebrate now; the score feed's goal is then skipped
  void testWin();
  int sendTestNotice();                // HTTP status from ntfy
}
