// Celly Light - QBall Creative - MIT licence
// Improv Wi-Fi over USB serial: lets the web flasher (ESP Web Tools) set up WiFi right after flashing.
#pragma once
#include <Arduino.h>

namespace Improv {
  bool feed(uint8_t b);   // true if the byte belonged to an Improv packet (don't treat it as a command)
  void poll();            // read and handle any waiting serial bytes (used while WiFi is connecting)
}
