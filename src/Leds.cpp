// Celly Light - QBall Creative - MIT licence
#include "Leds.h"
#include "Config.h"
#include "Settings.h"
#include "Teams.h"
#include "Celly.h"
#include <Adafruit_NeoPixel.h>

Leds leds;
static Adafruit_NeoPixel strip(MAX_PIXELS, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
static constexpr uint32_t FRAME_MS = 16;   // ~60 fps

// ---------- colour helpers ----------
static uint32_t teamColor(bool secondary) {
  const Team* t = findTeam(Celly::team());
  if (!t) return 0xFF0000;
  return secondary ? t->secondary : t->primary;
}

static uint32_t colorFor(ColorMode mode, uint32_t custom, bool second) {
  switch (mode) {
    case ColorMode::GoalRed:       return 0xFF0000;
    case ColorMode::TeamPrimary:   return teamColor(false);
    case ColorMode::TeamSecondary: return teamColor(true);
    case ColorMode::TeamRotate:    return teamColor(second);
    case ColorMode::Custom:        return custom;
  }
  return 0xFF0000;
}

uint32_t goalColorA() { return colorFor(settings.goalColorMode, settings.goalCustomColor, false); }
uint32_t goalColorB() { return colorFor(settings.goalColorMode, settings.goalCustomColor, true); }
uint32_t idleColor()  { return colorFor(settings.idleColorMode, settings.idleCustomColor, false); }

// ---------- setup ----------
static void ledTask(void*) {
  for (;;) {
    leds.update();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void Leds::begin() {
  strip.begin();
  strip.updateLength(settings.pixelCount);
  strip.setBrightness(min<uint8_t>(settings.brightness, BRIGHTNESS_CAP));
  strip.clear();
  strip.show();
  // Own task on core 1 so network requests never freeze an animation
  xTaskCreatePinnedToCore(ledTask, "leds", 4096, nullptr, 2, nullptr, 1);
}

// Called from other tasks: just flag it; the LED task applies it.
void Leds::applySettings() {
  settingsDirty = true;
  needsDraw = true;
}

int Leds::logical(int i) const {
  int n = settings.pixelCount;
  i %= n;
  if (i < 0) i += n;
  return settings.reverseRotation ? (n - 1 - i) : i;
}

void Leds::setPixel(int i, uint32_t rgb, uint8_t scale) {
  uint8_t r = ((rgb >> 16) & 0xFF) * scale / 255;
  uint8_t g = ((rgb >> 8) & 0xFF) * scale / 255;
  uint8_t b = (rgb & 0xFF) * scale / 255;
  strip.setPixelColor(logical(i), r, g, b);
}

void Leds::clear() { strip.clear(); }

// ---------- control ----------
void Leds::setEffect(LedEffect e) {
  effect = e;
  effectStart = millis();
  effectDuration = 0;
  lastFrame = 0;
  needsDraw = true;
}

void Leds::showIdleOrOff(bool switchedOn) {
  idleAfter = switchedOn;                 // remembered for when a celebration ends
  if (celebrating()) return;
  setEffect(switchedOn && settings.idleGlow ? LedEffect::Idle : LedEffect::Off);
}

void Leds::playGoal(uint32_t durationMs) {
  setEffect(LedEffect::Goal);
  effectDuration = durationMs;
}

void Leds::playWin(uint32_t durationMs) {
  setEffect(LedEffect::Win);
  effectDuration = durationMs;
}

void Leds::stop(bool switchedOn) {
  effect = LedEffect::Off;
  showIdleOrOff(switchedOn);
}

// ---------- frames ----------
void Leds::update() {
  if (settingsDirty) {
    settingsDirty = false;
    strip.clear();
    strip.show();                               // blank old length before shrinking
    strip.updateLength(settings.pixelCount);
    strip.setBrightness(min<uint8_t>(settings.brightness, BRIGHTNESS_CAP));
  }
  uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  lastFrame = now;
  uint32_t t = now - effectStart;

  switch (effect) {
    case LedEffect::Off:
    case LedEffect::Idle:
      if (!needsDraw) return;                   // static: draw once
      needsDraw = false;
      if (effect == LedEffect::Off) clear(); else frameIdle();
      strip.show();
      return;
    case LedEffect::Goal:
      if (effectDuration && t >= effectDuration) { stop(idleAfter); return; }
      frameGoal(t);
      break;
    case LedEffect::Win:
      if (effectDuration && t >= effectDuration) { stop(idleAfter); return; }
      frameWin(t);
      break;
    case LedEffect::Setup:
      framePulse(t, 0x0040FF, 2000);
      break;
    case LedEffect::Connecting:
      frameChase(t, 0xFFFFFF);
      break;
  }
  strip.show();
}

// Rotating beacon: a bright band with a soft tail, like an arena light.
// Last 25% of the celebration switches to a strobe.
void Leds::frameGoal(uint32_t t) {
  const int n = settings.pixelCount;
  const uint32_t a = goalColorA(), b = goalColorB();
  clear();

  bool strobePhase = effectDuration && t > effectDuration * 3 / 4;
  if (strobePhase) {
    bool on = (t / 80) % 2 == 0;
    uint32_t c = ((t / 160) % 2 == 0) ? a : b;
    if (on) for (int i = 0; i < n; i++) setPixel(i, c, 255);
    return;
  }

  // ~1 revolution per second. Narrow beams with dark gaps between them, so the
  // rotation still reads through a diffused dome (24 LEDs: 3 lit + 3 tail per beam).
  float pos = fmodf(t * n * 1.0f / 1000.0f, (float)n);
  int band = max(2, n / 8);
  for (int k = 0; k < band * 2; k++) {
    int idx = (int)pos - k;
    float fade = 1.0f - (float)k / (band * 2);
    uint32_t c = (k < band || a == b) ? a : b;
    setPixel(idx, c, (uint8_t)(255 * fade * fade));
  }
  // Mirror band on the opposite side (two-sided beacon)
  for (int k = 0; k < band * 2; k++) {
    int idx = (int)pos + n / 2 - k;
    float fade = 1.0f - (float)k / (band * 2);
    uint32_t c = (a == b) ? a : b;
    setPixel(idx, c, (uint8_t)(255 * fade * fade));
  }
}

// Win: halves in primary/secondary spinning, with a pulse.
void Leds::frameWin(uint32_t t) {
  const int n = settings.pixelCount;
  const uint32_t a = teamColor(false), b = teamColor(true);
  float spin = fmodf(t * n / 1000.0f, (float)n);
  float pulse = 0.6f + 0.4f * sinf(t / 1000.0f * 2 * PI * 1.5f);
  for (int i = 0; i < n; i++) {
    int rel = ((int)(i + spin)) % n;
    setPixel(i, rel < n / 2 ? a : b, (uint8_t)(255 * pulse));
  }
}

void Leds::frameIdle() {
  clear();
  uint8_t scale = (uint8_t)(255UL * settings.idleBrightness / 100);
  uint32_t c = idleColor();
  bool rotate = settings.idleColorMode == ColorMode::TeamRotate;
  for (int i = 0; i < settings.pixelCount; i++) {
    uint32_t pc = rotate && (i % 2) ? colorFor(ColorMode::TeamRotate, 0, true) : c;
    setPixel(i, pc, scale);
  }
}

void Leds::framePulse(uint32_t t, uint32_t color, uint16_t periodMs) {
  float p = 0.5f - 0.5f * cosf((t % periodMs) * 2 * PI / periodMs);
  uint8_t scale = (uint8_t)(20 + 100 * p);
  for (int i = 0; i < settings.pixelCount; i++) setPixel(i, color, scale);
}

void Leds::frameChase(uint32_t t, uint32_t color) {
  clear();
  int head = (t / 60) % settings.pixelCount;
  for (int k = 0; k < 3; k++) setPixel(head - k, color, 80 >> k);
}
