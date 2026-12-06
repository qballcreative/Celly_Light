// Celly Light - QBall Creative - MIT licence
// I2S audio to a MAX98357A. Plays the team's horn file, or the built-in
// default horn (DefaultHorn.h) when there is none. Runs in its own task so lights
// and network stay responsive.
#pragma once
#include <Arduino.h>

class Audio {
public:
  void begin();
  void playGoalHorn(const char* team, uint32_t maxMs);   // file if present, else built-in horn
  void playWinHorn(const char* team);                     // same horn, capped at 8 s
  void stop();
  bool playing() const { return active; }
  void pauseFiles(bool paused);                           // during horn upload/delete

  // Internal: worker task
  void run();

private:
  enum class Source : uint8_t { None, File, Builtin };
  volatile Source source = Source::None;
  volatile bool active = false;
  volatile bool filesPaused = false;
  volatile uint32_t playSeq = 0;
  volatile uint32_t startMs = 0;
  volatile uint32_t maxMs = 0;
  char filePath[24] = {0};
  bool ready = false;
};

extern Audio audio;
