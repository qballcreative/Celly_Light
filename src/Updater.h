// Celly Light - QBall Creative - MIT licence
// Over-the-WiFi updates from the Celly Light website (the same files the web installer uses).
// Checks a minute after start-up and then every 12 hours; installs only when asked.
#pragma once
#include <Arduino.h>

namespace Updater {
  void loop();                 // background check, and runs a requested install
  bool check();                // read the latest version from the site now (blocks a few seconds)
  bool requestInstall();       // queue the install; it runs on the next loop
  bool available();            // a newer version than this one is on the site
  bool busy();                 // install queued or running
  const String& latest();      // newest version on the site, "" if not checked yet
  const String& status();      // last result, for the control page
}
