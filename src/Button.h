// Celly Light - QBall Creative - MIT licence
// One button: counts quick presses (single/double/triple) and detects a long hold.
#pragma once
#include <Arduino.h>

enum class ButtonEvent : uint8_t { None, Single, Double, Triple, LongHold };

class Button {
public:
  void begin(uint8_t pin, uint32_t holdMs = 10000) {
    this->pin = pin;
    this->holdMs = holdMs;
    pinMode(pin, INPUT_PULLUP);
  }

  // Call every loop; returns an event once when it completes.
  ButtonEvent poll() {
    uint32_t now = millis();
    bool down = digitalRead(pin) == LOW;

    if (down != lastRaw) { lastRaw = down; changedAt = now; }
    if (now - changedAt < DEBOUNCE_MS) return ButtonEvent::None;

    if (down && !stable) {                 // pressed
      stable = true;
      pressedAt = now;
      holdFired = false;
    } else if (!down && stable) {          // released
      stable = false;
      if (!holdFired) { clicks++; lastRelease = now; }
    }

    if (stable && !holdFired && now - pressedAt >= holdMs) {
      holdFired = true;
      clicks = 0;
      return ButtonEvent::LongHold;
    }

    if (!stable && clicks > 0 && now - lastRelease > CLICK_GAP_MS) {
      uint8_t c = clicks;
      clicks = 0;
      if (c == 1) return ButtonEvent::Single;
      if (c == 2) return ButtonEvent::Double;
      return ButtonEvent::Triple;
    }
    return ButtonEvent::None;
  }

private:
  static constexpr uint32_t DEBOUNCE_MS = 30;
  static constexpr uint32_t CLICK_GAP_MS = 400;
  uint8_t pin = 0;
  uint32_t holdMs = 10000;
  bool lastRaw = false, stable = false, holdFired = false;
  uint32_t changedAt = 0, pressedAt = 0, lastRelease = 0;
  uint8_t clicks = 0;
};
