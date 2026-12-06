// Celly Light - QBall Creative - MIT licence
// NHL teams with LED-friendly colours. Dark official colours (black, very dark
// navy) barely show on LEDs, so some secondaries are swapped for a visible one.
#pragma once
#include <Arduino.h>

struct Team {
  const char* code;
  const char* name;
  uint32_t primary;    // 0xRRGGBB
  uint32_t secondary;
};

const Team TEAMS[] = {
  {"ANA", "Anaheim Ducks",          0xF47A38, 0xB9975B},
  {"BOS", "Boston Bruins",          0xFFB81C, 0xFFFFFF},
  {"BUF", "Buffalo Sabres",         0x003087, 0xFFB81C},
  {"CGY", "Calgary Flames",         0xC8102E, 0xF1BE48},
  {"CAR", "Carolina Hurricanes",    0xCC0000, 0xFFFFFF},
  {"CHI", "Chicago Blackhawks",     0xCF0A2C, 0xFFFFFF},
  {"COL", "Colorado Avalanche",     0x6F263D, 0x236192},
  {"CBJ", "Columbus Blue Jackets",  0x002654, 0xCE1126},
  {"DAL", "Dallas Stars",           0x006847, 0x8F8F8C},
  {"DET", "Detroit Red Wings",      0xCE1126, 0xFFFFFF},
  {"EDM", "Edmonton Oilers",        0xFF4C00, 0x041E42},
  {"FLA", "Florida Panthers",       0xC8102E, 0xB9975B},
  {"LAK", "Los Angeles Kings",      0xA2AAAD, 0xFFFFFF},
  {"MIN", "Minnesota Wild",         0x154734, 0xA6192E},
  {"MTL", "Montreal Canadiens",     0xAF1E2D, 0x192168},
  {"NSH", "Nashville Predators",    0xFFB81C, 0x041E42},
  {"NJD", "New Jersey Devils",      0xCE1126, 0xFFFFFF},
  {"NYI", "New York Islanders",     0x00539B, 0xF47D30},
  {"NYR", "New York Rangers",       0x0038A8, 0xCE1126},
  {"OTT", "Ottawa Senators",        0xDA1A32, 0xB79257},
  {"PHI", "Philadelphia Flyers",    0xF74902, 0xFFFFFF},
  {"PIT", "Pittsburgh Penguins",    0xFCB514, 0xFFFFFF},
  {"SJS", "San Jose Sharks",        0x006D75, 0xEA7200},
  {"SEA", "Seattle Kraken",         0x99D9D9, 0xE9072B},
  {"STL", "St. Louis Blues",        0x002F87, 0xFCB514},
  {"TBL", "Tampa Bay Lightning",    0x002868, 0xFFFFFF},
  {"TOR", "Toronto Maple Leafs",    0x00205B, 0xFFFFFF},
  {"UTA", "Utah Mammoth",           0x69B3E7, 0xFFFFFF},
  {"VAN", "Vancouver Canucks",      0x00205B, 0x00843D},
  {"VGK", "Vegas Golden Knights",   0xB4975A, 0xC8102E},
  {"WSH", "Washington Capitals",    0xC8102E, 0x041E42},
  {"WPG", "Winnipeg Jets",          0x004C97, 0xAC162C},
};
constexpr size_t TEAM_COUNT = sizeof(TEAMS) / sizeof(TEAMS[0]);

// Returns nullptr if the code is unknown.
inline const Team* findTeam(const char* code) {
  if (!code) return nullptr;
  for (size_t i = 0; i < TEAM_COUNT; i++) {
    if (strcasecmp(TEAMS[i].code, code) == 0) return &TEAMS[i];
  }
  return nullptr;
}
