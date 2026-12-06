// Celly Light - QBall Creative - MIT licence
#include "Horns.h"
#include "Settings.h"
#include "Teams.h"
#include "Audio.h"
#include <LittleFS.h>

namespace {
  bool mounted = false;
  File uploadFile;
  String uploadTeam;
  const char* TMP_PATH = "/horns/_upload.tmp";

  uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
  uint16_t rd16(const uint8_t* p) { return p[0] | (p[1] << 8); }
}

bool Horns::begin() {
  mounted = LittleFS.begin(true);            // formats on first use
  if (mounted && !LittleFS.exists("/horns")) LittleFS.mkdir("/horns");
  Serial.printf("[Horns] storage %s (%u/%u KB used)\n", mounted ? "ready" : "FAILED",
                (unsigned)(usedBytes() / 1024), (unsigned)(totalBytes() / 1024));
  return mounted;
}

bool Horns::ready() { return mounted; }
String Horns::path(const char* team) { return String("/horns/") + team + ".wav"; }
bool Horns::exists(const char* team) { return mounted && LittleFS.exists(path(team)); }
size_t Horns::totalBytes() { return mounted ? LittleFS.totalBytes() : 0; }
size_t Horns::usedBytes() { return mounted ? LittleFS.usedBytes() : 0; }

uint32_t Horns::openWav(File& f) {
  uint8_t h[12];
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return 0;
  uint32_t rate = 0;
  uint16_t format = 0, channels = 0, bits = 0;
  while (f.available() >= 8) {
    uint8_t ck[8];
    f.read(ck, 8);
    uint32_t size = rd32(ck + 4);
    if (!memcmp(ck, "fmt ", 4)) {
      uint8_t fb[16];
      if (size < 16 || f.read(fb, 16) != 16) return 0;
      format = rd16(fb); channels = rd16(fb + 2); rate = rd32(fb + 4); bits = rd16(fb + 14);
      if (size > 16) f.seek(f.position() + size - 16);
    } else if (!memcmp(ck, "data", 4)) {
      bool ok = format == 1 && channels == 1 && bits == 16 && (rate == 11025 || rate == 22050);
      return ok ? rate : 0;
    } else {
      f.seek(f.position() + size + (size & 1));
    }
  }
  return 0;
}

uint32_t Horns::durationMs(const char* team) {
  if (!exists(team)) return 0;
  File f = LittleFS.open(path(team), "r");
  if (!f) return 0;
  uint32_t rate = openWav(f);
  uint32_t bytes = f.available();
  f.close();
  return rate ? (uint32_t)((uint64_t)bytes * 1000 / (rate * 2)) : 0;
}

bool Horns::remove(const char* team) {
  if (!exists(team)) return false;
  audio.pauseFiles(true);
  bool ok = LittleFS.remove(path(team));
  audio.pauseFiles(false);
  return ok;
}

void Horns::pruneNonFavorites() {
  if (!mounted) return;
  String doomed[16];
  int n = 0;
  File dir = LittleFS.open("/horns");
  for (File f = dir.openNextFile(); f && n < 16; f = dir.openNextFile()) {
    String name = f.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    if (name.endsWith(".wav") && !isFavorite(name.substring(0, name.length() - 4).c_str())) doomed[n++] = "/horns/" + name;
  }
  dir.close();
  audio.pauseFiles(true);
  for (int i = 0; i < n; i++) LittleFS.remove(doomed[i]);
  audio.pauseFiles(false);
}

String Horns::listJson() {
  String json = "[";
  if (mounted) {
    File dir = LittleFS.open("/horns");
    bool first = true;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      String name = f.name();
      int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      if (!name.endsWith(".wav")) continue;
      String team = name.substring(0, name.length() - 4);
      if (!first) json += ",";
      first = false;
      json += "{\"team\":\"" + team + "\",\"kb\":" + String((unsigned)(f.size() / 1024)) +
              ",\"sec\":" + String(durationMs(team.c_str()) / 1000.0f, 1) + "}";
    }
    dir.close();
  }
  return json + "]";
}

bool Horns::beginUpload(const char* team, size_t expectedBytes, String& error) {
  const Team* t = findTeam(team);
  if (!mounted) { error = "Storage not available."; return false; }
  if (!t) { error = "Unknown team."; return false; }
  if (!isFavorite(t->code)) { error = String("Add ") + t->code + " to favourites first."; return false; }

  size_t existing = 0;
  if (exists(t->code)) { File e = LittleFS.open(path(t->code), "r"); existing = e.size(); e.close(); }
  size_t freeBytes = totalBytes() - usedBytes() + existing;
  if (expectedBytes == 0 || expectedBytes + 16384 > freeBytes) {
    error = "Not enough space: " + String((unsigned)(expectedBytes / 1024)) + " KB needed, " +
            String((unsigned)(freeBytes / 1024)) + " KB free.";
    return false;
  }
  audio.pauseFiles(true);
  if (existing) LittleFS.remove(path(t->code));
  uploadFile = LittleFS.open(TMP_PATH, "w");
  if (!uploadFile) { audio.pauseFiles(false); error = "Could not create file."; return false; }
  uploadTeam = t->code;
  return true;
}

bool Horns::writeUpload(const uint8_t* data, size_t len) {
  if (!uploadFile) return false;
  if (uploadFile.write(data, len) != len) { abortUpload(); return false; }
  return true;
}

bool Horns::endUpload() {
  if (!uploadFile) return false;
  uploadFile.close();
  bool ok = LittleFS.rename(TMP_PATH, path(uploadTeam.c_str()));
  audio.pauseFiles(false);
  // Reject files the player can't use
  if (ok && durationMs(uploadTeam.c_str()) == 0) { LittleFS.remove(path(uploadTeam.c_str())); ok = false; }
  return ok;
}

void Horns::abortUpload() {
  if (uploadFile) uploadFile.close();
  if (mounted) LittleFS.remove(TMP_PATH);
  audio.pauseFiles(false);
}
