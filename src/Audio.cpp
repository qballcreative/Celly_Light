// Celly Light - QBall Creative - MIT licence
#include "Audio.h"
#include "Config.h"
#include "Settings.h"
#include "Horns.h"
#include "DefaultHorn.h"
#include <ESP_I2S.h>
#include <LittleFS.h>

Audio audio;
static I2SClass i2s;
static constexpr uint32_t SAMPLE_RATE = 22050;
static constexpr size_t FRAMES = 256;          // stereo frames per write

static float volumeGain() {
  float v = settings.volume / 100.0f;
  return v * v;                                // perceptual curve
}

static void taskEntry(void*) { audio.run(); }

void Audio::begin() {
#ifdef CELLY_NO_AUDIO
  Serial.println("[Audio] disabled in this build (simulator)");
  return;                                      // Wokwi doesn't emulate the S3's I2S
#endif
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
  ready = i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  Serial.printf("[Audio] I2S %s\n", ready ? "ready" : "FAILED");
  xTaskCreatePinnedToCore(taskEntry, "audio", 6144, nullptr, 3, nullptr, 0);
}

void Audio::playGoalHorn(const char* team, uint32_t ms) {
  if (!filesPaused && Horns::exists(team)) {
    snprintf(filePath, sizeof(filePath), "/horns/%s.wav", team);
    source = Source::File;
  } else {
    source = Source::Builtin;
  }
  maxMs = ms;
  startMs = millis();
  playSeq = playSeq + 1;
  active = true;
}

void Audio::playWinHorn(const char* team) {
  playGoalHorn(team, 8000);
}

void Audio::stop() { active = false; }

void Audio::pauseFiles(bool paused) {
  if (paused && source == Source::File) active = false;
  filesPaused = paused;
}

// ---------------- built-in horn (IMA ADPCM) ----------------
static_assert(DEFAULT_HORN_RATE == SAMPLE_RATE, "default horn must match the I2S rate");
static const int16_t ADPCM_STEPS[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
  50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,
  598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,
  4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
  20350,22385,24623,27086,29794,32767};
static const int8_t ADPCM_INDEX[8] = {-1,-1,-1,-1,2,4,6,8};

struct AdpcmState { int32_t pred = 0; int idx = 0; uint32_t pos = 0; };

static int16_t adpcmNext(AdpcmState& st) {
  uint8_t byte = DEFAULT_HORN_ADPCM[st.pos >> 1];
  uint8_t code = (st.pos & 1) ? (byte >> 4) : (byte & 0x0F);   // low nibble first
  st.pos++;
  int32_t step = ADPCM_STEPS[st.idx];
  int32_t diff = step >> 3;
  if (code & 4) diff += step;
  if (code & 2) diff += step >> 1;
  if (code & 1) diff += step >> 2;
  st.pred += (code & 8) ? -diff : diff;
  if (st.pred > 32767) st.pred = 32767; else if (st.pred < -32768) st.pred = -32768;
  st.idx += ADPCM_INDEX[code & 7];
  if (st.idx < 0) st.idx = 0; else if (st.idx > 88) st.idx = 88;
  return (int16_t)st.pred;
}

// ---------------- worker ----------------
void Audio::run() {
  static int16_t buf[FRAMES * 2];
  static int16_t mono[FRAMES];
  File file;
  uint32_t openedSeq = 0, fileRate = 0;
  AdpcmState adpcm;
  int16_t prev = 0;
  bool wasActive = false;

  for (;;) {
    if (!active || !ready) {
      if (file) file.close();
      if (wasActive && ready) {                 // flush silence so the DMA doesn't loop old audio
        memset(buf, 0, sizeof(buf));
        for (int i = 0; i < 4; i++) i2s.write((uint8_t*)buf, sizeof(buf));
      }
      wasActive = false;
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    wasActive = true;
    uint32_t elapsed = millis() - startMs;
    if (maxMs && elapsed >= maxMs) { active = false; continue; }

    if (openedSeq != playSeq) {                 // new request
      openedSeq = playSeq;
      if (file) file.close();
      adpcm = AdpcmState();
      prev = 0;
      if (source == Source::File) {
        file = LittleFS.open(filePath, "r");
        fileRate = file ? Horns::openWav(file) : 0;
        if (!fileRate) { if (file) file.close(); source = Source::Builtin; }
      }
    }

    float gain = volumeGain();
    size_t frames = 0;

    if (source == Source::File) {
      if (filesPaused) { active = false; continue; }
      size_t want = (fileRate == 11025) ? FRAMES / 2 : FRAMES;
      size_t got = file.read((uint8_t*)mono, want * 2) / 2;
      if (got == 0) { file.close(); active = false; continue; }
      for (size_t i = 0; i < got; i++) {
        int16_t s = (int16_t)(mono[i] * gain);
        if (fileRate == 11025) {                // 2x upsample, linear
          int16_t mid = (int16_t)(((int32_t)prev + s) / 2);
          buf[frames * 2] = mid; buf[frames * 2 + 1] = mid; frames++;
        }
        buf[frames * 2] = s; buf[frames * 2 + 1] = s; frames++;
        prev = s;
      }
    } else {                                    // built-in horn
      for (; frames < FRAMES && adpcm.pos < DEFAULT_HORN_SAMPLES; frames++) {
        int16_t smp = (int16_t)(adpcmNext(adpcm) * gain);
        buf[frames * 2] = smp; buf[frames * 2 + 1] = smp;
      }
      if (adpcm.pos >= DEFAULT_HORN_SAMPLES) active = false;
    }
    i2s.write((uint8_t*)buf, frames * 4);
  }
}
