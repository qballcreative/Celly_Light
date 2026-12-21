// Celly Light - QBall Creative - MIT licence
// All user settings, stored in flash (NVS) so they survive power loss.
#pragma once
#include <Arduino.h>
#include "Config.h"

enum class ColorMode : uint8_t {
  GoalRed      = 0,  // classic red goal light
  TeamPrimary  = 1,
  TeamSecondary= 2,
  TeamRotate   = 3,  // primary + secondary
  Custom       = 4,
};

struct Settings {
  // Device / network
  char deviceName[32];
  char wifiSsid[33];
  char wifiPass[65];

  // Teams
  char follow[4];                          // PRIMARY team: its schedule, prompts, and where it returns after a game
  char favorites[MAX_FAVORITES][4];        // includes the primary team
  uint8_t favoriteCount;
  char promptTeams[MAX_FAVORITES][4];      // other favourites that also get pre-game prompts
  uint8_t promptCount;

  // Light
  ColorMode goalColorMode;
  uint32_t goalCustomColor;               // 0xRRGGBB
  uint8_t brightness;                     // 0..BRIGHTNESS_CAP
  uint8_t flashHz;                        // goal flashes per second, 1..10
  bool idleGlow;
  uint8_t idleBrightness;                 // 0..100 (% of brightness)
  uint8_t idleLeds;                       // how many LEDs glow: 0 = all, 4, or 1
  ColorMode idleColorMode;                // TeamPrimary / TeamSecondary / TeamRotate / Custom
  uint32_t idleCustomColor;
  bool reverseRotation;
  uint8_t pixelCount;

  // Sound / celebration
  uint8_t volume;                         // 0..100
  uint16_t broadcastDelaySec;             // 0..MAX_BROADCAST_DELAY
  uint8_t celebrationSec;                 // light length when no horn file
  bool winCelebration;
  bool manualGoals;
  bool zeroDelayEachGame;                 // broadcast delay starts at 0 for each new game (tune it with "Goal on my TV")                       // goal fires on a button/app press; the score feed confirms it

  // Alerts / arming
  bool alwaysOn;
  char ntfyTopic[65];
  uint8_t notifyLeadMin;                  // 5..180
};

extern Settings settings;

void settingsDefaults(Settings& s);
void settingsLoad();
void settingsSave();
void settingsClearWifi();

bool isFavorite(const char* code);
bool addFavorite(const char* code);       // false if full or invalid
bool removeFavorite(const char* code);
bool promptsFor(const char* code);        // other favourite with pre-game prompts on
void setPromptFor(const char* code, bool on);
void prunePrompts();                      // drop prompt entries that are no longer favourites
