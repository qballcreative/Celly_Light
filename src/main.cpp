// Celly Light - QBall Creative - MIT licence
// Celebrates your team's goals in the game you're watching.
//
// Button: single = test goal, double = volume step, triple = on/off for this game,
//         hold 10 s = forget WiFi and open the setup hotspot.
// Serial (115200) for bench testing: g = test goal, w = test win, i = on, o = off, s = status.
#include <Arduino.h>
#include "Config.h"
#include "Settings.h"
#include "Leds.h"
#include "Audio.h"
#include "Horns.h"
#include "Button.h"
#include "Net.h"
#include "Celly.h"
#include "Web.h"
#include "Improv.h"
#include "Updater.h"

static Button button;

static void printStatus() {
  const GameInfo& g = Celly::game();
  Serial.printf("\n[Celly Light %s] %s  ip=%s  follow=%s  on=%d (game %lu)\n", CELLY_VERSION,
                Net::setupMode() ? "SETUP" : (Net::online() ? "online" : "offline"),
                Net::ip().c_str(), settings.follow, Celly::isOn(), (unsigned long)Celly::onForGame());
  if (g.valid) Serial.printf("  game %lu %s %d - %d %s state=%u\n", (unsigned long)g.id,
                             g.away, g.awayScore, g.homeScore, g.home, (unsigned)g.state);
}

static void handleSerial() {
  while (Serial.available()) {
    int c = Serial.read();
    if (Improv::feed((uint8_t)c)) continue;   // WiFi setup from the web flasher
    switch (c) {
      case 'g': Celly::testGoal(); break;
      case 'w': Celly::testWin(); break;
      case 'i': Celly::switchOn(0, "serial"); break;
      case 'o': Celly::switchOff("serial"); break;
      case 's': printStatus(); break;
      default: break;
    }
  }
}

static void handleButton() {
  switch (button.poll()) {
    case ButtonEvent::Single:
      // just after a goal (or while one waits out the delay): sync the delay to the TV; otherwise a test goal
      if (settings.manualGoals) Celly::manualGoal();
      else if (Celly::canSync()) Celly::syncToTv(false);
      else Celly::testGoal();
      break;
    case ButtonEvent::Double:
      settings.volume = settings.volume >= 100 ? 20 : min(100, settings.volume + 20);
      settingsSave();
      audio.playGoalHorn("", 600);              // short blast of the built-in horn at the new level
      Serial.printf("[Celly] volume %u%%\n", settings.volume);
      break;
    case ButtonEvent::Triple:
      if (Celly::onForGame() || Celly::extraCount()) Celly::switchOffAll("button");   // off for everything
      else Celly::switchOn(0, "button");
      break;
    case ButtonEvent::LongHold:
      Serial.println("[Celly] Forgetting WiFi");
      settingsClearWifi();
      delay(300);
      ESP.restart();
      break;
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\nCelly Light %s by QBall Creative\n", CELLY_VERSION);

  settingsLoad();
  leds.begin();
  button.begin(PIN_BUTTON);
  Horns::begin();
  audio.begin();
  Net::begin();                                // joins WiFi or opens the setup hotspot

  if (Net::online()) {
    Celly::begin();
    Web::begin();
    Serial.printf("[Celly] Control page: http://%s.local  or  http://%s\n", MDNS_HOST, Net::ip().c_str());
  }
}

void loop() {
  Net::loop();
  if (Net::online()) {
    Web::loop();
    Celly::loop();
    Updater::loop();
  }
  handleButton();
  handleSerial();
  delay(1);
}
