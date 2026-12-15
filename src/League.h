// Celly Light - QBall Creative - MIT licence
// One interface for score data, so other leagues (AHL, OHL...) can be added later.
#pragma once
#include <Arduino.h>
#include <time.h>

enum class GameState : uint8_t { None, Scheduled, PreGame, Live, Intermission, Final };

struct GameInfo {
  bool valid = false;
  uint32_t id = 0;
  char home[4] = {0};
  char away[4] = {0};
  int homeScore = 0;
  int awayScore = 0;
  time_t startUtc = 0;
  GameState state = GameState::None;
  uint8_t period = 0;

  bool isHome(const char* team) const { return strcasecmp(home, team) == 0; }
  int scoreFor(const char* team) const { return isHome(team) ? homeScore : awayScore; }
  int scoreAgainst(const char* team) const { return isHome(team) ? awayScore : homeScore; }
  const char* opponent(const char* team) const { return isHome(team) ? away : home; }
  bool live() const { return state == GameState::Live || state == GameState::Intermission; }
};

class League {
public:
  virtual ~League() = default;
  virtual const char* name() const = 0;
  // Next game for the team that is not finished (today's game if live).
  virtual bool findNextGame(const char* team, GameInfo& out) = 0;
  // Refresh score/state of a known game.
  virtual bool refresh(GameInfo& game) = 0;
  // All games on a date ("YYYY-MM-DD") across the league. Returns count, or -1 on error.
  virtual int gamesOn(const char* date, GameInfo* out, int max) { return -1; }
  // Feed test: total goals in this game as each data source reports it right now (-1 = that request failed).
  // Sources: 0 = game summary, uncached (what the light uses), 1 = play-by-play, uncached, 2 = league scoreboard (cached).
  static constexpr int FEEDS = 3;
  virtual void probeFeeds(const GameInfo& game, int totals[FEEDS]) { for (int i = 0; i < FEEDS; i++) totals[i] = -1; }
};

League& activeLeague();   // NHL for now
extern String leagueError;  // last score-data failure ("" when the last request worked), shown on the control page
