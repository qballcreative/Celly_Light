// Celly Light - QBall Creative - MIT licence
// Team goal horn files in flash: /horns/<TEAM>.wav (16-bit mono PCM, 11025 or 22050 Hz).
#pragma once
#include <Arduino.h>
#include <FS.h>

namespace Horns {
  bool begin();                              // mount LittleFS
  bool ready();
  String path(const char* team);
  bool exists(const char* team);
  uint32_t durationMs(const char* team);     // 0 if none / unreadable
  size_t totalBytes();
  size_t usedBytes();
  bool remove(const char* team);
  void pruneNonFavorites();                  // delete horns of teams no longer favourites
  String listJson();                         // [{"team":"EDM","sec":12.0,"kb":260},...]

  // Reads a WAV header; leaves the file at the start of the samples.
  // Returns the sample rate, or 0 if the format is not supported.
  uint32_t openWav(File& f);

  // Upload support (used by the web server)
  bool beginUpload(const char* team, size_t expectedBytes, String& error);
  bool writeUpload(const uint8_t* data, size_t len);
  bool endUpload();
  void abortUpload();
}
