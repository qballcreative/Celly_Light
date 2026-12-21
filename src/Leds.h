// Celly Light - QBall Creative - MIT licence
// Non-blocking LED effects for the ring. Call update() every loop.
#pragma once
#include <Arduino.h>

enum class LedEffect : uint8_t {
  Off,
  Idle,       // dim glow while switched on and waiting
  Goal,       // rotating beacon, then strobe
  Win,        // team colours rotating
  Setup,      // slow blue pulse: setup hotspot active
  Connecting, // white chase: joining WiFi
};

class Leds {
public:
  void begin();                               // starts its own animation task
  void update();                              // run by the LED task; don't call elsewhere

  void showIdleOrOff(bool switchedOn);        // idle glow if on & enabled, else off
  void playGoal(uint32_t durationMs);
  void playGoalIn(uint32_t durationMs, uint32_t a, uint32_t b);   // goal flash in given colours (another watched game)
  void playWin(uint32_t durationMs);
  void setEffect(LedEffect e);
  void stop(bool switchedOn);                 // end any celebration
  void applySettings();                       // pixel count / brightness changed

  bool celebrating() const { return effect == LedEffect::Goal || effect == LedEffect::Win; }
  LedEffect current() const { return effect; }

private:
  LedEffect effect = LedEffect::Off;
  uint32_t effectStart = 0;
  uint32_t effectDuration = 0;
  uint32_t lastFrame = 0;
  bool idleAfter = false;
  volatile bool needsDraw = false;            // static effects redraw on the LED task
  volatile bool settingsDirty = false;
  volatile bool colorsFixed = false;          // playGoalIn: these colours instead of the goal colour setting
  volatile uint32_t fixedA = 0, fixedB = 0;

  void frameGoal(uint32_t t);
  void frameWin(uint32_t t);
  void frameIdle();
  void framePulse(uint32_t t, uint32_t color, uint16_t periodMs);
  void frameChase(uint32_t t, uint32_t color);
  void clear();
  void setPixel(int i, uint32_t rgb, uint8_t scale);
  int logical(int i) const;                   // applies rotation direction
};

extern Leds leds;

// Colours resolved from settings and the followed team
uint32_t goalColorA();
uint32_t goalColorB();     // second colour for rotate mode (same as A otherwise)
uint32_t idleColor();
