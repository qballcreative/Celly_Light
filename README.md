# Celly Light

**A WiFi goal light that celebrates your team's goals in the game you're watching.**
By QBall Creative · MIT licence

Celly Light stays dark and silent until you switch it on for a game. Before puck drop your phone asks "Watching?". Tap **Turn On**, and every goal by your team sets off the horn and a rotating beacon, timed to match your TV. It switches itself off after the game.

## Features

- Off by default; pre-game phone prompt (free **ntfy** app) with Turn On / Skip
- Turn on/off any time from the control page or the button, including mid-game
- Broadcast delay (0–120 s) so the celebration matches your TV or stream
- Your team's real horn: upload any audio clip from your phone; it's trimmed and converted for you
- Today's games: pick any NHL game, favourite or not, and choose who you're cheering for. Lights use that team's colours; its horn plays if you've uploaded one, otherwise the built-in horn
- A primary team (gets the pre-game prompt; the light returns to it after every game) plus up to 5 more favourites, each with its own horn (22 kHz, up to 12 s on 8 MB boards). Turn on pre-game prompts per favourite with the 🔔
- Goal light colour: classic red, team colours, or any custom colour; adjustable brightness
- Idle glow while waiting for goals (on by default, adjustable)
- Optional win celebration in team colours (only when switched on)
- Reversible rotation for wall or ceiling mounting
- Phone control page at `cellylight.local`; firmware updates over WiFi

## Parts

| Qty | Part |
|---|---|
| 1 | ESP32-S3 board, 8 MB flash (e.g. ESP32-S3-DevKitC-1 N8R2). 4 MB boards work with less horn storage. |
| 1 | WS2812B LED ring, 24 LEDs, 5 V (72 mm) |
| 1 | MAX98357A I2S amplifier breakout |
| 1 | Speaker, 40 mm, 4 Ω 3 W |
| 1 | USB-C panel-mount power breakout (VBUS/GND) |
| 1 | Tactile push button, 6×6 mm |
| 1 | 1000 µF 16 V electrolytic capacitor |
| 1 | 390–470 Ω resistor |
| 1 | 5 V 2 A (or more) USB power supply |

## Wiring

| From | To |
|---|---|
| USB-C VBUS (5 V) | LED ring 5V, amp VIN, ESP32 5V pin |
| USB-C GND | LED ring GND, amp GND, ESP32 GND (all grounds together) |
| USB-C D− | ESP32 GPIO 19 (breakout jack only; twist with D+) |
| USB-C D+ | ESP32 GPIO 20 (breakout jack only) |
| ESP32 GPIO 4 | 390–470 Ω resistor → LED ring DIN |
| ESP32 GPIO 5 | Amp BCLK |
| ESP32 GPIO 6 | Amp LRC |
| ESP32 GPIO 7 | Amp DIN |
| ESP32 GPIO 0 | Button → GND (also BOOT: hold while plugging in to force flashing mode) |
| Amp + / − | Speaker |
| 1000 µF capacitor | Across 5V and GND at the LED ring (stripe = negative) |

Leave the amp's GAIN and SD pins unconnected. Pins can be changed in `src/Config.h`.

Don't power the light through the ESP32's own USB port. Use its USB port only for the first flash, with the main power unplugged.

## Installing the firmware

1. Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO** extension.
2. Open this folder. Plug the ESP32 into your computer over USB.
3. Click **Upload** (environment `esp32s3_8mb`, or `esp32s3_4mb` for 4 MB boards). The first flash must be over USB.
4. Later updates: build, then upload `.pio/build/esp32s3_8mb/firmware.bin` from the control page (**Device → Firmware update**).

## Testing without hardware

**Logic tests:** `sh test/logic/run.sh` runs the controller against scripted games (goals, overturned goals, delay, win/loss, auto-off, always-on). Needs a C++ compiler (macOS: `xcode-select --install`).

**Wokwi simulator** (LEDs, button, WiFi, live NHL data, control page; no sound):
1. Install the **Wokwi Simulator** extension in VS Code and activate its free licence when asked.
2. In PlatformIO, build the **wokwi** environment.
3. Press **Cmd + Shift + P → Wokwi: Start Simulator**. The `diagram.json` circuit opens with the ring and button.
4. The simulated board joins Wokwi's WiFi on its own. Open **http://localhost:8180** for the control page.

## First-time setup

1. Power on. The ring pulses blue: Celly Light has opened a WiFi hotspot called **Celly-Light-Setup**.
2. Join it on your phone. A setup page opens (if not, browse to `192.168.4.1`). Pick your home WiFi and enter the password.
3. It restarts and joins your WiFi. On your home WiFi, open **http://cellylight.local** (or the IP shown in the serial monitor). Add it to your home screen.
4. **Teams:** pick your primary team, then add up to 5 more favourites (🔔 turns on their pre-game prompts).
5. **Teams → Goal horns:** pick an audio file of your team's horn, set start and length, then **Convert & Upload**.
6. **Sound:** set the broadcast delay. Use **Now → Test → Goal** while watching a replay to match your TV.
7. **Alerts:** install the **ntfy** app (iOS/Android), subscribe to the topic shown, and tap **Send test notification**.

## Button

| Press | Action |
|---|---|
| Single | Test goal celebration |
| Double | Volume step (20% → 100%, then back to 20%) |
| Triple | Switch on/off for the current game |
| Hold 10 s | Forget WiFi and open the setup hotspot |

## Light signals

| Ring | Meaning |
|---|---|
| White chase | Joining WiFi |
| Slow blue pulse | Setup hotspot open |
| Dim team glow | Switched on, waiting for goals |
| Off | Switched off (normal) |

## Notes and limitations

- Scores come from the NHL's public web API, which is unofficial and could change.
- The ntfy Turn On / Skip buttons reach Celly Light on your home WiFi only (by design: not home, stays off). If a button doesn't respond, tap the notification to open the control page.
- A default goal horn is built in (`src/DefaultHorn.h`). Upload your own per team on the Sound tab; only share horns you have the rights to.
- To change the built-in horn: `python3 tools/make_default_horn.py your_horn.mp3` (needs ffmpeg), then rebuild.
- Built for the NHL. Score data is behind a "league" module (`src/League.h`) so other leagues can be added.

## Credits

- Inspired by [NHLGoalLight](https://github.com/RevelRob/NHLGoalLight) by RevelRob: thanks, Rob, for the idea and the encouragement.
- Firmware: original code by QBall Creative, written from the Celly Light spec.
- Default goal horn: recorded live and edited (looped, reverb) by Darrell Portz / QBall Creative.
- Enclosure: original design by QBall Creative. Print files and assembly guide on MakerWorld (link coming soon).
- Libraries: Adafruit NeoPixel (LGPL-3.0), ArduinoJson (MIT), Espressif Arduino core.

## Licence

MIT. See `LICENSE`.

## Enclosure

The 3D-printed enclosure (print files, plates and the illustrated assembly guide) is published on MakerWorld: _link coming soon_.

## Web flasher (install from the browser)

**Home:** https://celly.qballcreative.com · **Install:** https://celly.qballcreative.com/install.html · **Parts list:** https://celly.qballcreative.com/parts.html

The `docs/` folder is a one-page installer built on ESP Web Tools. Hosted on GitHub Pages, it lets anyone install Celly Light from Chrome or Edge on a computer with no software, then set up WiFi on the same page (Improv Wi-Fi).

To publish a new version:
1. Bump `CELLY_VERSION` in `src/Config.h`.
2. In the PlatformIO terminal: `python tools/build_web_flasher.py` (builds both boards, writes `docs/firmware/*.bin` and the manifests).
3. Commit and push. GitHub Pages serves `docs/`.

First-time GitHub Pages setup: repo **Settings → Pages → Build and deployment → Deploy from a branch → main, /docs → Save**.

Tests for the Improv protocol: `sh test/improv/run.sh`.
