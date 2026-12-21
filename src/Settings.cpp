// Celly Light - QBall Creative - MIT licence
#include "Settings.h"
#include "Teams.h"
#include <Preferences.h>
#include <esp_random.h>

Settings settings;
static Preferences prefs;
static const char* NS = "celly";

static void copyStr(char* dst, size_t size, const String& src) {
  strncpy(dst, src.c_str(), size - 1);
  dst[size - 1] = '\0';
}

void settingsDefaults(Settings& s) {
  memset(&s, 0, sizeof(s));
  strcpy(s.deviceName, "Celly Light");
#ifdef CELLY_DEFAULT_SSID
  strcpy(s.wifiSsid, CELLY_DEFAULT_SSID);      // simulator build: join Wokwi's open WiFi
#endif
  strcpy(s.follow, "EDM");
  strcpy(s.favorites[0], "EDM");
  s.favoriteCount = 1;

  s.goalColorMode = ColorMode::GoalRed;
  s.goalCustomColor = 0xFF0000;
  s.brightness = 230;
  s.idleGlow = true;
  s.idleBrightness = 15;
  s.idleLeds = 4;
  s.flashHz = 6;
  s.idleColorMode = ColorMode::TeamPrimary;
  s.idleCustomColor = 0xFFFFFF;
  s.reverseRotation = false;
  s.pixelCount = 24;

  s.volume = 70;
  s.broadcastDelaySec = 0;
  s.celebrationSec = 15;
  s.winCelebration = true;

  s.alwaysOn = false;
  s.manualGoals = false;
  s.zeroDelayEachGame = true;
  s.notifyLeadMin = 30;
  // Hard-to-guess ntfy topic so strangers can't read your notices
  snprintf(s.ntfyTopic, sizeof(s.ntfyTopic), "celly-%08lx%04lx",
           (unsigned long)esp_random(), (unsigned long)(esp_random() & 0xFFFF));
}

static String favoritesToCsv() {
  String csv;
  for (uint8_t i = 0; i < settings.favoriteCount; i++) {
    if (i) csv += ',';
    csv += settings.favorites[i];
  }
  return csv;
}

static String promptsToCsv() {
  String csv;
  for (uint8_t i = 0; i < settings.promptCount; i++) {
    if (i) csv += ',';
    csv += settings.promptTeams[i];
  }
  return csv;
}

static void favoritesFromCsv(const String& csv) {
  settings.favoriteCount = 0;
  int start = 0;
  while (start < (int)csv.length() && settings.favoriteCount < MAX_FAVORITES) {
    int comma = csv.indexOf(',', start);
    if (comma < 0) comma = csv.length();
    String code = csv.substring(start, comma);
    code.trim();
    if (findTeam(code.c_str()) && !isFavorite(code.c_str())) {
      copyStr(settings.favorites[settings.favoriteCount++], 4, code);
    }
    start = comma + 1;
  }
}

void settingsLoad() {
  settingsDefaults(settings);
  prefs.begin(NS, true);
  if (!prefs.isKey("ver")) {           // first boot: keep defaults, save them
    prefs.end();
    settingsSave();
    return;
  }
  copyStr(settings.deviceName, sizeof(settings.deviceName), prefs.getString("name", settings.deviceName));
  copyStr(settings.wifiSsid, sizeof(settings.wifiSsid), prefs.getString("ssid", ""));
  copyStr(settings.wifiPass, sizeof(settings.wifiPass), prefs.getString("pass", ""));
  copyStr(settings.follow, sizeof(settings.follow), prefs.getString("follow", settings.follow));
  favoritesFromCsv(prefs.getString("favs", "EDM"));
  String pr = prefs.getString("prompts", "");

  settings.goalColorMode   = (ColorMode)prefs.getUChar("gMode", (uint8_t)settings.goalColorMode);
  settings.goalCustomColor = prefs.getULong("gColor", settings.goalCustomColor);
  settings.brightness      = min<uint8_t>(prefs.getUChar("bright", settings.brightness), BRIGHTNESS_CAP);
  settings.idleGlow        = prefs.getBool("idle", settings.idleGlow);
  settings.idleBrightness  = prefs.getUChar("idleBr", settings.idleBrightness);
  settings.flashHz         = constrain(prefs.getUChar("flashHz", settings.flashHz), 1, 10);
  settings.idleColorMode   = (ColorMode)prefs.getUChar("iMode", (uint8_t)settings.idleColorMode);
  settings.idleLeds        = prefs.getUChar("iLeds", settings.idleLeds);
  settings.idleCustomColor = prefs.getULong("iColor", settings.idleCustomColor);
  settings.reverseRotation = prefs.getBool("reverse", settings.reverseRotation);
  settings.pixelCount      = constrain(prefs.getUChar("pixels", settings.pixelCount), 1, MAX_PIXELS);

  settings.volume            = prefs.getUChar("vol", settings.volume);
  settings.broadcastDelaySec = min<uint16_t>(prefs.getUShort("delay", 0), MAX_BROADCAST_DELAY);
  settings.celebrationSec    = constrain(prefs.getUChar("celSec", settings.celebrationSec), 3, MAX_CELEBRATION_SEC);
  settings.winCelebration    = prefs.getBool("win", settings.winCelebration);

  settings.alwaysOn      = prefs.getBool("always", settings.alwaysOn);
  settings.manualGoals   = prefs.getBool("manual", settings.manualGoals);
  settings.zeroDelayEachGame = prefs.getBool("zeroDelay", settings.zeroDelayEachGame);
  settings.notifyLeadMin = constrain(prefs.getUChar("lead", settings.notifyLeadMin), 5, 180);
  String topic = prefs.getString("topic", "");
  if (topic.length() >= 6) copyStr(settings.ntfyTopic, sizeof(settings.ntfyTopic), topic);
  prefs.end();

  // The primary team must always be a favourite
  if (!findTeam(settings.follow)) strcpy(settings.follow, settings.favoriteCount ? settings.favorites[0] : "EDM");
  if (!isFavorite(settings.follow)) addFavorite(settings.follow);

  int start = 0;                       // other favourites with prompts on
  while (start < (int)pr.length()) {
    int comma = pr.indexOf(',', start);
    if (comma < 0) comma = pr.length();
    setPromptFor(pr.substring(start, comma).c_str(), true);
    start = comma + 1;
  }
}

void settingsSave() {
  prefs.begin(NS, false);
  prefs.putUChar("ver", 1);
  prefs.putString("name", settings.deviceName);
  prefs.putString("ssid", settings.wifiSsid);
  prefs.putString("pass", settings.wifiPass);
  prefs.putString("follow", settings.follow);
  prefs.putString("favs", favoritesToCsv());
  prefs.putString("prompts", promptsToCsv());

  prefs.putUChar("gMode", (uint8_t)settings.goalColorMode);
  prefs.putULong("gColor", settings.goalCustomColor);
  prefs.putUChar("bright", settings.brightness);
  prefs.putBool("idle", settings.idleGlow);
  prefs.putUChar("idleBr", settings.idleBrightness);
  prefs.putUChar("flashHz", settings.flashHz);
  prefs.putUChar("iMode", (uint8_t)settings.idleColorMode);
  prefs.putUChar("iLeds", settings.idleLeds);
  prefs.putULong("iColor", settings.idleCustomColor);
  prefs.putBool("reverse", settings.reverseRotation);
  prefs.putUChar("pixels", settings.pixelCount);

  prefs.putUChar("vol", settings.volume);
  prefs.putUShort("delay", settings.broadcastDelaySec);
  prefs.putUChar("celSec", settings.celebrationSec);
  prefs.putBool("win", settings.winCelebration);

  prefs.putBool("always", settings.alwaysOn);
  prefs.putBool("manual", settings.manualGoals);
  prefs.putBool("zeroDelay", settings.zeroDelayEachGame);
  prefs.putString("topic", settings.ntfyTopic);
  prefs.putUChar("lead", settings.notifyLeadMin);
  prefs.end();
}

void settingsClearWifi() {
  settings.wifiSsid[0] = '\0';
  settings.wifiPass[0] = '\0';
  settingsSave();
}

bool isFavorite(const char* code) {
  for (uint8_t i = 0; i < settings.favoriteCount; i++) {
    if (strcasecmp(settings.favorites[i], code) == 0) return true;
  }
  return false;
}

bool addFavorite(const char* code) {
  const Team* t = findTeam(code);
  if (!t) return false;
  if (isFavorite(t->code)) return true;
  if (settings.favoriteCount >= MAX_FAVORITES) return false;
  strcpy(settings.favorites[settings.favoriteCount++], t->code);
  return true;
}

bool removeFavorite(const char* code) {
  for (uint8_t i = 0; i < settings.favoriteCount; i++) {
    if (strcasecmp(settings.favorites[i], code) == 0) {
      for (uint8_t j = i + 1; j < settings.favoriteCount; j++) strcpy(settings.favorites[j - 1], settings.favorites[j]);
      settings.favoriteCount--;
      return true;
    }
  }
  return false;
}

bool promptsFor(const char* code) {
  for (uint8_t i = 0; i < settings.promptCount; i++) {
    if (strcasecmp(settings.promptTeams[i], code) == 0) return true;
  }
  return false;
}

void setPromptFor(const char* code, bool on) {
  const Team* t = findTeam(code);
  if (!t) return;
  if (on) {
    if (promptsFor(t->code) || !isFavorite(t->code) || !strcmp(t->code, settings.follow)) return;
    if (settings.promptCount < MAX_FAVORITES) strcpy(settings.promptTeams[settings.promptCount++], t->code);
  } else {
    for (uint8_t i = 0; i < settings.promptCount; i++) {
      if (strcmp(settings.promptTeams[i], t->code) == 0) {
        for (uint8_t j = i + 1; j < settings.promptCount; j++) strcpy(settings.promptTeams[j - 1], settings.promptTeams[j]);
        settings.promptCount--;
        return;
      }
    }
  }
}

void prunePrompts() {
  for (uint8_t i = 0; i < settings.promptCount;) {
    const char* c = settings.promptTeams[i];
    if (!isFavorite(c) || !strcmp(c, settings.follow)) setPromptFor(c, false);
    else i++;
  }
}
