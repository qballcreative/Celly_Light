// Celly Light - QBall Creative - MIT licence
// WiFi: joins your network, or opens the "Celly-Light-Setup" hotspot with a
// setup page. Also sets the clock (NTP) and the cellylight.local name.
#pragma once
#include <Arduino.h>

namespace Net {
  void begin();              // blocks up to ~20 s while connecting
  void loop();
  bool online();             // joined home WiFi
  bool setupMode();          // hotspot active
  bool clockSet();           // NTP time available
  String ip();
}
