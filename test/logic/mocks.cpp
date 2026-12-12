#include "Arduino.h"
#include "Audio.h"
#include "Horns.h"
#include "Net.h"
#include "League.h"
#include "LittleFS.h"
#include "WiFi.h"
uint32_t g_ms = 1000; int g_posts = 0;
SerialC Serial; FSC LittleFS; WiFiC WiFi; ESPC ESP;
// Audio mock: counts horns
int g_goalHorns = 0, g_winHorns = 0; char g_hornTeam[4] = {0};
Audio audio;
void Audio::begin(){} void Audio::playGoalHorn(const char* t,uint32_t){g_goalHorns++; strncpy(g_hornTeam,t,3);} void Audio::playWinHorn(const char*){g_winHorns++;}
void Audio::stop(){} void Audio::pauseFiles(bool){} void Audio::run(){}
// Horns mock: no files
namespace Horns { bool exists(const char*){return false;} uint32_t durationMs(const char*){return 0;} }
// Net mock
namespace Net { bool online(){return true;} bool clockSet(){return true;} String ip(){return String("192.168.1.50");} }
// Fake league driven by the test
GameInfo g_game; bool g_hasGame = true; int g_fetches = 0;
GameInfo g_day[8]; int g_dayCount = 0;
struct FakeLeague : League { const char* name() const override {return "FAKE";}
  bool findNextGame(const char*, GameInfo& out) override { g_fetches++; out = g_hasGame ? g_game : GameInfo(); return true; }
  bool refresh(GameInfo& g) override { g_fetches++; if (g.id == g_game.id) g = g_game;
    for (int i = 0; i < g_dayCount; i++) if (g.id == g_day[i].id) g = g_day[i]; return true; }
  int gamesOn(const char*, GameInfo* out, int max) override { int n = g_dayCount < max ? g_dayCount : max;
    for (int i = 0; i < n; i++) out[i] = g_day[i]; return n; } };
static FakeLeague fake; League& activeLeague(){ return fake; }
String leagueError;
