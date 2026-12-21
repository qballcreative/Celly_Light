# Celly Light

**A WiFi goal light that celebrates your team's goals in the game you're watching.**
By QBall Creative · MIT licence

Celly Light stays dark and silent until you switch it on for a game. Before puck drop your phone asks "Watching?". Tap **Turn On**, and every goal by your team sets off the horn and a flashing dome in your team's colours, timed to match your TV. It switches itself off after the game.

## Features

- Off by default; pre-game phone prompt (free **ntfy** app) with Turn On / Skip
- Turn on/off any time from the control page or the button, including mid-game
- Broadcast delay (0–120 s) so the celebration matches your TV or stream. Sets itself: when the goal shows on your TV, tap **📺 Goal on my TV** (or press the light's button)
- Manual goal trigger for fast streams: press the button (or **🚨 GOAL!** in the app) when you see the goal and it goes off instantly; the feed's goal is skipped when it arrives
- Your team's real horn: upload any audio clip from your phone; it's trimmed and converted for you
- Today's games: pick any NHL game, favourite or not, and choose who you're cheering for. Lights use that team's colours; its horn plays if you've uploaded one, otherwise the built-in horn
- Broadcast delay starts at 0 s for each new game (setting, on by default): pause your stream ~20 s at puck drop, and tap 📺 Goal on my TV on the first goal to set the delay for the rest of the game
- Also watching: follow up to 3 more games alongside the one on your TV. Pick per game how their goals show up: full horn + light, a quick flash in that team's colours + a phone alert, or a phone alert only. They alert right away (no broadcast delay), and the game on your TV always comes first
- A primary team (gets the pre-game prompt; the light returns to it after every game) plus up to 5 more favourites, each with its own horn (22 kHz, up to 12 s on 8 MB boards). Turn on pre-game prompts per favourite with the 🔔
- Goal light: the whole ring flashes, alternating your team's two colours (or classic red, or any custom colour). Adjustable brightness and flash speed (1–10 flashes a second)
- Idle glow while waiting for goals (on by default, adjustable)
- Optional win celebration in team colours (only when switched on)
- Phone control page at `cellylight.local`
- One-tap firmware updates over WiFi (**Device → Check for update**); the Now tab shows when a new version is out

## Parts

Full list with links, quantities and the per-light cost: **https://celly.qballcreative.com/parts.html**

| Qty | Part |
|---|---|
| 1 | ESP32-S3-DevKitC-1, 8 MB flash or more (N8R2, N8R8, N16R8). 4 MB boards work with less horn storage. |
| 1 | WS2812B LED ring, 24 LEDs, 5 V (72 mm OD / 54 mm ID) |
| 1 | MAX98357A I2S amplifier breakout |
| 1 | Speaker, 40 mm, 4 Ω 3 W |
| 1 | USB-C breakout with 5.1 kΩ CC resistors and D+/D− (power and data, so you can flash through the case) |
| 1 | Tactile push button, 6×6×5 mm |
| 1 | 1000 µF 16 V electrolytic capacitor |
| 1 | 390–470 Ω resistor |
| 1 | 5 V USB-C wall adapter, **2 A or more** (3 A recommended). A power-bar or computer USB port sags when the LEDs flash and the horn cuts out. |
| | Enclosure hardware: 4 M3 heat-set inserts; M3 button-head screws (4 × 16 mm, 3 × 6 mm, 2 × 8 mm) and 6 washers |
| | PETG: about 213 g black and 83 g **white** (translucent white or natural for the dome, not clear) |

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

Leave the amp's SD pin unconnected. GAIN sets the volume: unconnected = 9 dB; to GND = 12 dB (louder); through 100 kΩ to GND = 15 dB (loudest). Pins can be changed in `src/Config.h`.

Don't power the light through the ESP32's own USB port. Use its USB port only for the first flash, with the main power unplugged.

## Installing the firmware

**Easiest: from your browser.** Open **https://celly.qballcreative.com/install.html** in Chrome or Edge on a computer, plug the light in with a USB-C data cable, and click **Install**. The same page then sets up WiFi. No software needed. (If it won't connect, hold the button while plugging in to force flashing mode.)

**Updates:** on the control page, **Device → Check for update → Update**. It downloads and installs over WiFi. A downloaded `.bin` can also be uploaded there under **Install from a file instead** (use the app-only `celly-light-8mb-update.bin`, not the full installer image).

**From source (developers):**
1. Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO** extension.
2. Open this folder and plug the board into your computer over USB.
3. Click **Upload** (environment `esp32s3_8mb`, or `esp32s3_4mb` for 4 MB boards).

## Testing without hardware

**Logic tests:** `sh test/logic/run.sh` runs the controller against scripted games (goals, overturned goals, delay, win/loss, auto-off, always-on). Needs a C++ compiler (macOS: `xcode-select --install`).

**Wokwi simulator** (LEDs, button, WiFi, live NHL data, control page; no sound):
1. Install the **Wokwi Simulator** extension in VS Code and activate its free licence when asked.
2. In PlatformIO, build the **wokwi** environment.
3. Press **Cmd + Shift + P → Wokwi: Start Simulator**. The `diagram.json` circuit opens with the ring and button.
4. The simulated board joins Wokwi's WiFi on its own. Open **http://localhost:8180** for the control page.

## First-time setup

1. If you used the web installer, it has already asked for your WiFi; skip to step 4.
2. Otherwise power on. The ring pulses blue: Celly Light has opened a WiFi hotspot called **Celly-Light-Setup**. Join it on your phone; a setup page opens (if not, browse to `192.168.4.1`). Pick your home WiFi and enter the password.
3. It restarts and joins your WiFi.
4. On your home WiFi, open **http://cellylight.local** (or the IP shown by the installer). Add it to your home screen.
5. **Teams:** pick your primary team, then add up to 5 more favourites (🔔 turns on their pre-game prompts).
6. **Teams → Goal horns:** pick an audio file of your team's horn, set start and length, then **Convert & Upload**.
7. **Device → Game sync:** set the broadcast delay, or let it set itself: during a game, when a goal shows on your TV, tap **📺 Goal on my TV** on the Now tab or press the light's button. If your stream is ahead of the score feed, set **Goal trigger** to **Manual** and press the button or **🚨 GOAL!** when you see a goal. Or stay on Auto and pause your stream for about 20 s at the start of the game, then tap **📺 Goal on my TV** on the first goal to fine-tune the delay.
8. **Light:** set brightness, goal colours and flash speed.
9. **Alerts:** install the free **ntfy** app (iOS/Android), tap **+**, enter the topic shown on the Alerts tab (server **ntfy.sh**), allow notifications, then tap **Send test notification**.

## Button

| Press | Action |
|---|---|
| Single | Manual trigger: celebrate a goal now. Auto: within 90 s after a goal, sync the broadcast delay to your TV; otherwise a test goal |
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
- Timing: the light asks the NHL feed for an uncached answer each time (the feed's cache otherwise holds scores for ~19 s), so goals arrive as soon as the NHL posts them. The feed still posts goals a little after they happen. On slower streams the light goes off first and the delay lines it up; on cable and fast low-latency streams it can trail the TV by 10–20 s; use the Manual goal trigger there. Reviewed goals take longer, and a goal that's called back will already have been celebrated.
- The ntfy Turn On / Skip buttons reach Celly Light on your home WiFi only (by design: not home, stays off). If a button doesn't respond, tap the notification to open the control page.
- A default goal horn is built in (`src/DefaultHorn.h`). Upload your own per team on the Sound tab; only share horns you have the rights to.
- To change the built-in horn: `python3 tools/make_default_horn.py your_horn.mp3` (needs ffmpeg), then rebuild.
- Built for the NHL. Score data is behind a "league" module (`src/League.h`) so other leagues can be added.

## Credits

- Inspired by [NHLGoalLight](https://github.com/RevelRob/NHLGoalLight) by RevelRob: thanks, Rob, for the idea and the encouragement.
- Firmware: original code by QBall Creative, written from the Celly Light spec.
- Default goal horn: recorded live and edited (looped, reverb) by Darrell Portz / QBall Creative.
- Enclosure: original design by QBall Creative. Print files and assembly guide on [MakerWorld](https://makerworld.com/en/models/3826178-celly-light-wifi-hockey-goal-light).
- Libraries: Adafruit NeoPixel (LGPL-3.0), ArduinoJson (MIT), Espressif Arduino core.

## Licence

MIT. See `LICENSE`.

## Enclosure

The 3D-printed enclosure (print files, plates and the illustrated assembly guide) is published on MakerWorld: https://makerworld.com/en/models/3826178-celly-light-wifi-hockey-goal-light. The assembly guide is also at https://celly.qballcreative.com/celly-light-assembly-guide.pdf.

## Web flasher (install from the browser)

**Home:** https://celly.qballcreative.com · **Install:** https://celly.qballcreative.com/install.html · **Parts list:** https://celly.qballcreative.com/parts.html

The `docs/` folder is a one-page installer built on ESP Web Tools. Hosted on GitHub Pages, it lets anyone install Celly Light from Chrome or Edge on a computer with no software, then set up WiFi on the same page (Improv Wi-Fi).

To publish a new version:
1. Bump `CELLY_VERSION` in `src/Config.h`.
2. Commit and push. A GitHub Actions workflow (`.github/workflows/build-firmware.yml`) builds both boards with `tools/build_web_flasher.py` and commits `docs/firmware/*.bin` and the manifests. Lights pick up the new version from the manifest (Device → Check for update).
3. To build locally instead: `python tools/build_web_flasher.py` in the PlatformIO terminal.

First-time GitHub Pages setup: repo **Settings → Pages → Build and deployment → Deploy from a branch → main, /docs → Save**.

Tests for the Improv protocol: `sh test/improv/run.sh`.
