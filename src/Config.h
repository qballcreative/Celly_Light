// Celly Light - QBall Creative - MIT licence
// Hardware pins and fixed constants. Change pins here for other boards.
#pragma once
#include <Arduino.h>

#define CELLY_VERSION "0.1.32"

// ---- Pins (ESP32-S3; avoids strapping, USB and flash/PSRAM pins) ----
constexpr uint8_t PIN_LED_DATA   = 4;
constexpr uint8_t PIN_I2S_BCLK   = 5;
constexpr uint8_t PIN_I2S_LRC    = 6;
constexpr uint8_t PIN_I2S_DOUT   = 7;
constexpr uint8_t PIN_BUTTON     = 0;    // to GND, internal pull-up. GPIO 0 = BOOT: hold it while plugging in to force flashing mode
                                        // (the DevKitC's own BOOT button works as the button too)

// ---- Limits ----
constexpr uint8_t  MAX_FAVORITES       = 6;     // primary team + 5 more
constexpr uint8_t  MAX_PIXELS          = 60;
constexpr uint8_t  BRIGHTNESS_CAP      = 255;   // full brightness: 24 LEDs + ESP32 + amp stay under a 5V 3A supply
constexpr uint16_t MAX_BROADCAST_DELAY = 120;   // seconds
constexpr uint8_t  MAX_CELEBRATION_SEC = 30;
constexpr uint8_t  MAX_HORN_SEC        = 20;    // standard quality (11,025 Hz), small-flash boards
constexpr uint8_t  MAX_HORN_SEC_HQ     = 12;    // high quality (22,050 Hz): 6 horns x 12 s fits the 8 MB layout
constexpr uint32_t HQ_MIN_STORAGE_KB   = 3000;  // boards with at least this much horn storage use high quality

// ---- Network ----
constexpr const char* SETUP_AP_NAME = "Celly-Light-Setup";
constexpr const char* MDNS_HOST     = "cellylight";
constexpr const char* NTFY_SERVER   = "https://ntfy.sh";
constexpr const char* UPDATE_BASE_URL = "https://celly.qballcreative.com";   // manifest + update .bin, same as the web installer
#ifndef CELLY_FLASH_KEY
#define CELLY_FLASH_KEY "8mb"           // which firmware build to fetch: "8mb" or "4mb" (set in platformio.ini)
#endif
