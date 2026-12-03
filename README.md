# pico-pixoo-max

**Custom firmware for the Divoom Pixoo-Max 32×32 LED panel, on a Raspberry Pi Pico W. No Bluetooth, no app, no cloud.**

The Pixoo-Max is a Bluetooth-only, app-controlled pixel display. Inside, its LED board has its own microcontroller, fed with frames over a 14-pin cable by a Bluetooth SoC on a second board. This project **reverse-engineers that internal link**, removes the Bluetooth board and drives the LED board directly from a **Pico W**. The result is a Wi-Fi display with its own web page and optional Home Assistant data.

<p align="center"><img src="docs/images/screens.png" width="760" alt="Captured from the device: the clock with weather, three climate pages (outside, living room, bedroom) with thermometer and water-drop icons, and the doorbell and door-open notifications"><br>
<sub>Clock · Climate (outside, two rooms) · Doorbell · Door open (green phosphor theme, captured from the device)</sub><br><img src="docs/images/gifs.png" width="760" alt="GIF mode: fire, heart, blob and plasma playing on the panel"><br><sub>GIF mode with the four starter animations (full colour, scanlines on)</sub><br><img src="docs/images/city-gifs.png" width="760" alt="Ten original animations: Soviet panel blocks at night and a cyberpunk set"><br><sub>The city set: Soviet panel blocks with randomly switching windows, a snowy street, and the cyberpunk scenes</sub></p>

- **Seven screens, each with its own time.** Which ones rotate, and for how many seconds each, is set on the web page. Defaults: clock 60 s, climate 30 s, GIFs 60 s, each game 30 s (5 minutes per round).
  - **Clock:** PETSCII-style block digits that roll like an odometer when they change, a breathing colon, a seconds comet that sweeps smoothly, the date, and the weather from HA: an animated icon, the outside temperature, and the condition and humidity taking turns.
  - **Climate:** one page for outside and one per room (up to four), with temperature and humidity. MDI-style thermometer and water-drop icons fill up to the reading, the numbers roll in, and the pages slide.
  - **GIFs:** the next GIF every few seconds while the screen is up.
  - **Games: Snake, Blocks, Shooter, Maze.** The device plays them itself, live and never the same twice, and you can take any of them over from the web page's GAMES tab (arrow pad, or the keyboard arrows / WASD). After 15 s without input the computer plays again.
    - **Snake:** smooth half-cell motion. The AI takes the shortest path to the apple only if it can still reach its tail.
    - **Blocks:** randomly generated shapes of 1–4 cells fall into a 10×15 well and full rows clear. The AI tries every rotation and column. Human: ◀ ▶ move, ▲ turns, ▼ drops.
    - **Shooter:** a ship over a scrolling starfield; wobbling drones that shoot back, two-hit rocks and fast zig-zaggers; explosions; waves that get denser; three lives. Human: ◀ ▶ move, ▲ rapid fire. The ship fires on its own.
    - **Maze:** a first-person walk through a random stone maze (a raycaster, like the early-90s 3D shooters): collect gold gems, find the green exit door before the time bar runs out; mazes grow each level. Human: ▲ step, ◀ ▶ turn, ▼ turn around.
- **Live streaming from a computer.** `tools/stream.py` sends 32×32 frames over Wi-Fi (UDP, ~25 fps): a test pattern, any GIF, or with ffmpeg any video, a webcam or a region of your screen (a game running on the computer, for instance). While frames arrive they take over the panel, and 1.5 s after the last one the screens are back. Notifications still show on top.
- **Smooth.** Rendered at 50 fps, the panel's own refresh rate. Animations run on the clock time, so a slow network request never slows them down.
- **GIF mode.** Upload animated GIFs from the web page (drag and drop). 32×32 pixel art, or anything up to 480×480 (Divoom's 320×320 exports) scaled down on the device. They rotate on their own screen, or Home Assistant can show one on demand (`/api/gifs/play`). Comes with 18 original animations drawn for the 32×32 grid: Soviet panel blocks at night with windows switching on and off, a teal snowy street with a glowing lamp, a cyberpunk set (rainy neon skyline, synthwave, buzzing OPEN sign, flying traffic, robotic eye, code rain, code rain with initials, rooftop cat, vending machine), a self-playing snake game, a first-person walk through a torch-lit stone corridor (a tiny raycaster, with an original one-eyed slime and a crystal blaster), plus fire, heart, blob and plasma.
- **Looks like an old monitor.** Green, amber or white phosphor tint, full colour, or a custom tint from a colour picker (GIFs keep their own colours). LED "scanlines" and a CRT-style wipe between screens.
- **Doorbell and door notifications.** The device watches two HA binary sensors itself (no automations needed): the doorbell rings a shaking bell (VISITOR), and the door shows OPEN or CLOSED with a swinging-door animation. Full screen, pulsing border, over everything, and bright enough to see at night.
- **Safe mode.** If the firmware keeps restarting (four starts in a row that don't last two minutes), it comes up with only Wi-Fi, the web page and OTA, so a fixed build can still be flashed without a USB cable.
- **Weather in icons.** Animated pixel icons in the spirit of Material Design Icons (what HA uses) for every HA weather condition, plus 8×8 mini icons on the clock.
- **Home Assistant, optional.** Reads a temperature sensor, a weather entity and four more entities over HA's REST API with a long-lived token. Nothing to install on the HA side. Without HA it's a Wi-Fi clock.
- **Configured from its own web page.** First boot opens a setup hotspot. After that everything is set at `http://<device-ip>/`, including a live mirror of the panel. HTTP Basic auth, a DNS-rebinding/CSRF guard, OTA updates.
- **Built from one Pico W and a few wires.** No level shifters, no extra regulator. The Pico's 3.3 V output powers the LED board (≈1.5 W at full white).
- **The protocol is documented** ([PROTOCOL.md](PROTOCOL.md)), along with how it was found: [docs/REVERSE-ENGINEERING.md](docs/REVERSE-ENGINEERING.md). A spare Pico W did the job of the logic analyzer.

> ⚠️ **Not affiliated with Divoom.** This replaces the device's electronics. It voids the warranty and can't be undone without the original mainboard (keep it). The Pixoo-Max contains a 5000 mAh LiPo: unplug it before working inside, and don't short its leads.

---

## How it works

```
                   stock                                   this project
┌──────────────┐  14-pin FFC  ┌──────────────┐       ┌───────────┐   wires   ┌──────────────┐
│ MainBoard    │ ───────────► │ LEDBoard     │       │ Pico W    │ ────────► │ LEDBoard     │
│ Anyka AK1052 │  SPI frames  │ GD32F330     │       │ PIO SPI   │  same     │ GD32F330     │
│ (Bluetooth)  │ ◄─────────── │ + drivers    │       │ WiFi, web │  protocol │ + drivers    │
└──────────────┘  UART status └──────────────┘       └───────────┘           └──────────────┘
```

The LED board's GD32 does all LED scanning and PWM. It just needs **a 32×32 RGB frame every 20 ms**: seven SPI transfers of `AA len cmd data BB` messages, raw RGB888, plus a brightness message. Details: [PROTOCOL.md](PROTOCOL.md).

## Hardware

| Part | Notes |
|---|---|
| Divoom Pixoo-Max | LEDBoard REV1-2 (GD32F330G8 MCU). Other board revisions are untested |
| Raspberry Pi Pico W | RP2040 + Wi-Fi. Any Pico W. (The plain Pico would work for the panel, but has no Wi-Fi) |
| ~12 thin wires | soldered to test pads on the back of the LED board. No other parts |
| 5 V USB supply | ≥ 0.5 A. The whole build draws ~1 W normally, ~1.5 W at full white |

Wiring, pad photos and power notes: **[WIRING.md](WIRING.md)**.

| Signal | Pico | LED-board pad |
|---|---|---|
| SPI CS / SCK / MOSI | GP7 / GP8 / GP9 | P11 / P10 / P9 |
| Power enable | GP3 / GP4 | P14 / P15 |
| Static levels | GP2 high, GP5/GP10/GP11 low | P3 / P16, P17, P13 |
| Status UART (from the GD32) | GP6 | RX0 |
| LED-board supply | **3V3 OUT** (pin 36) | P18. **Never 5 V** |
| Ground | GND | P4 |

## Quick start

You need [PlatformIO](https://platformio.org/install/cli) and a micro-USB **data** cable.

```bash
git clone https://github.com/Krasnov777/pico-pixoo-max.git
cd pico-pixoo-max/firmware
cp src/secrets.h.example src/secrets.h      # set WEB_PASSWORD and OTA_PASSWORD: long random values
pio run                                     # first build downloads the toolchain
```

**First flash:** hold **BOOTSEL** while plugging the Pico in, then `pio run -t upload` (or copy `.pio/build/pixoo/firmware.uf2` to the `RPI-RP2` drive). After that, `pio run -t upload` works without BOOTSEL as long as the firmware is running.

**First boot:** with no Wi-Fi configured, the panel shows `SETUP` and scrolls the name of an open hotspot, **`PIXOO-xxxx`**.
1. Join it and open **http://192.168.4.1/**. Log in with `WEB_USER` / `WEB_PASSWORD` from `secrets.h`.
2. **NETWORK**: enter your Wi-Fi (2.4 GHz), then **Save**. The device restarts and joins it. If the join fails three times on first setup, the hotspot comes back.
3. Open the page at the device's IP (shown in your router's client list). mDNS is deliberately off; see the notes below.

## The web page

A single self-contained page in the firmware (works over the hotspot too), with scanlines and phosphor glow, in the style of [PET-PC](https://github.com/Krasnov777/esp32-pet-pc).

<p align="center"><img src="docs/images/web-display.png" width="560" alt="The DISPLAY tab of the web page: BRIGHTNESS, LOOK and ROTATION cards in green phosphor"></p>

| Tab | What |
|---|---|
| **LIVE** | the panel mirrored as glowing dots, SHOW NOW buttons with the current screen highlighted |
| **GAMES** | game selector (SNAKE, BLOCKS, SHOOTER, MAZE), arrow pad, keyboard arrows / WASD, score box (who plays, SCORE, HI). No mirror here: watch the panel |
| **DISPLAY** | BRIGHTNESS (live slider, night window with its own brightness), LOOK (theme with a colour picker for the custom tint, scanlines, seconds bar, 12/24 h), ROTATION (per screen on/off and seconds, full cycle length) |
| **GIFS** | PLAYBACK (seconds per GIF, tint on/off), LIBRARY (used/free meter, drag-and-drop upload, previews, play now, delete) |
| **SYSTEM** | jump buttons to: STATUS; HOME ASSISTANT (URL, token (write-only), **Test connection**, weather entity, outside temperature/humidity with current values, refresh interval); ROOMS (four rooms: label, temperature, humidity, current values); NOTIFICATIONS (doorbell and door sensors with their display times); TIME (time zone list or any POSIX TZ string, NTP server); WI-FI (network, device name); DEVICE (restart, factory reset) |

The header shows time, Wi-Fi signal, HA and panel link at a glance, and the save bar at the bottom has **Discard** and **Save**.

## Home Assistant

1. In HA: profile → **Security** → **Long-lived access tokens** → **Create token**. A non-admin HA user just for devices is a good idea.
2. **SYSTEM** tab, HOME ASSISTANT section: your HA URL with the port (`http://homeassistant.local:8123`, https works too), the token, then **Test connection**.
3. Entities:
   - **Weather:** any `weather.*` entity (condition, temperature, humidity).
   - **Outside temperature / humidity:** numeric sensors. Left empty, the weather entity's values are used.
   - **Climate screen:** up to four rooms, each a 4-letter label, a temperature sensor and (optionally) a humidity sensor.
   - **Notifications:** a doorbell `binary_sensor` (on = ringing, e.g. Reolink's `…_visitor`) and a door contact `binary_sensor` (on = open).

One small request per entity: a quick first round after boot, then round-robin over the refresh interval. The doorbell is checked every 2 s and the door every 3 s. Only clean off→on / on→off changes count, so an HA restart or `unavailable` never fires a notification. HA unreachable: retry after 10 s; token rejected: after 60 s.

## Notifications

<p align="center"><img src="docs/images/icons.png" width="760" alt="All pixel icons: weather conditions, the doorbell and door icons, and the 8x8 clock icons, with their animation frames"><br>
<sub>The icon set with its animation frames: weather (top), doorbell and door, and the 8×8 clock icons</sub></p>

The device polls the doorbell and door sensors itself, so HA needs no automation or `rest_command`. The doorbell shows a shaking bell with **VISITOR**; the door shows **OPEN** or **CLOSED** (closed can be turned off). How long each stays up is set on the SYSTEM tab (HOME ASSISTANT section). While one is shown, the panel is at least at half brightness, also in the night window. To try one without the sensors, call `POST /api/notify?event=doorbell|open|closed` (`?clear=1` ends one early).

## Streaming

```bash
export PIXOO_PASSWORD=...                                   # the web page password
python3 tools/stream.py <device-ip> --test                  # moving test pattern
python3 tools/stream.py <device-ip> --gif party.gif         # a GIF from the computer, no upload
python3 tools/stream.py <device-ip> --ffmpeg -i video.mp4   # needs ffmpeg (brew install ffmpeg)
python3 tools/stream.py <device-ip> --crop 640:640:100:200 --ffmpeg -f avfoundation -framerate 30 -i 1
                                                            # a square of the Mac's screen
```

How it works: `POST /api/stream` (with the web login) starts a session and returns a random token. Frames then go to UDP port 7777 as three packets each (`"PXS1"`, token, frame number, chunk, chunk count, 1024 RGB bytes), so only someone who can log in can stream. The session ends a minute after the last frame. It uses ~7 KB of RAM on the device. The computer does the capturing and scaling.

## GIFs from Home Assistant

A `rest_command` shows a GIF when something happens (doorbell, washing done, someone home):

```yaml
rest_command:
  pixoo_gif:
    url: "http://<device-ip>/api/gifs/play?name={{ name }}&s={{ seconds | default(10) }}"
    method: POST
    username: !secret pixoo_user
    password: !secret pixoo_password
```

Then call `rest_command.pixoo_gif` with `name: heart` from an automation.

**Big or wide GIFs** (scenes, 320×320 Divoom exports, artwork) look much better as a hand-picked square crop than squeezed whole into 32×32:

```bash
python3 tools/gif32.py scene.gif --preview p.png        # look at p.png (32-px grid) and pick a square
python3 tools/gif32.py scene.gif small.gif --crop 120,40,96 --max-frames 40
```

Then upload `small.gif` on the GIFS tab. Respect the artists' licences: GIFs you don't own are for your own panel only.

## API

All routes need HTTP Basic auth and must be addressed to the device itself (Host/Origin guard).

| Route | |
|---|---|
| `GET /api/state` | status: version, uptime, Wi-Fi, HA status and last request time, safe mode, panel link, frames sent, current screen (`screen`), current readings |
| `GET /api/config` · `POST /api/config` | settings as JSON. POST merges a partial patch; empty `wifi.pass` / `ha.token` keep the stored secret |
| `GET /api/frame` | the current 32×32 frame as 6144 hex characters |
| `POST /api/screen?n=0..6` | show a screen (clock, climate, GIFs, snake, blocks, shooter, maze) for its time, even if it isn't in the rotation |
| `POST /api/stream` · `?stop=1` | start a streaming session: `{port, token}` for `tools/stream.py` (see Streaming) |
| `POST /api/game?game=snake\|blocks\|shooter\|maze&dir=up\|right\|down\|left` | take a game over / play it; returns the score and best |
| `POST /api/brightness?v=0..30` | live brightness (Save in the page persists it) |
| `POST /api/notify?event=doorbell\|open\|closed` · `?clear=1` | show a notification now (test) / end it |
| `GET /api/icons` | notification + weather icon names |
| `GET /api/gifs` · `POST /api/gifs` | GIF list + space left · multipart upload (`file`, optional `?name=`) |
| `GET /api/gifs/file?name=` · `POST /api/gifs/delete?name=` | the GIF itself (previews) · delete |
| **`POST /api/gifs/play?name=&s=10`** | show one GIF now for `s` seconds, then resume (no `name` = next) |
| `POST /api/test?p=white\|red\|green\|blue\|off&b=0..30` | solid-colour test pattern, auto-off after 2 min (for power measurements) |
| `POST /api/ha/test` · `/api/restart` · `/api/reset` | HA connection test, restart, factory reset |

## Updating over Wi-Fi

```bash
python3 ~/.platformio/packages/framework-arduinopico/tools/espota.py \
  -i <device-ip> -p 2040 -a <OTA_PASSWORD> -f .pio/build/pixoo/firmware.bin -r
```

Compressed images work too, and need a third less space for the update: `gzip -9 -k firmware.bin`, then send `firmware.bin.gz` (the OTA bootloader unpacks it).

The arduino-pico OTA listens on **UDP 2040** (espota's default 8266 won't answer). The device connects back to your computer, so a firewall between them must allow that (`-P <port>` pins the port). Settings survive updates.

## Notes and gotchas

- **Safe mode** (`safe_mode` in `/api/state`, `SAFE MODE` on the panel). A reboot counter in RAM that survives a reset (not a power cycle) counts starts that don't reach two minutes of uptime; on the fourth, only Wi-Fi, web and OTA run. An OTA upload resets the counter. To leave it, wait two minutes and restart. In safe mode the device sends the gateway a small UDP packet every 10 s: an idle Pico W was seen dropping off the network for minutes. Don't use `WiFi.ping()` for that, because it blocks until the watchdog fires when ICMP gets no answer.
- **Keep big objects off the stack.** Core 0 has an 8 KB stack; a 3 KB local canvas overflowed it, corrupted the frame-buffer lock and froze the panel (0.3.2). A core-1 watchdog now reboots if frames stop.
- **No mDNS.** `MDNS.begin()` (LEAmDNS) hung core 0 right after the Wi-Fi join on this setup, so mDNS is off and `ArduinoOTA.begin(false)` is used. Use the IP.
- **Watchdog.** A 20 s hardware watchdog reboots the device if core 0 hangs. If core 0 stops looping, core 1 paints `HANG <stage>` on the panel, which is handy when the USB serial dies with it.
- **OTA leaves its image behind.** The arduino-pico OTA loader never deletes the staged `firmware.bin` (~600 KB) from LittleFS; the firmware removes it at boot (otherwise GIF space is 0).
- **Brightness 0** is the panel's dimmest step and looks almost dark. 1–30 is the usable range.
- **HA requests block core 0** for 30–70 ms each (about one a second with the doorbell and door watched). Core 1 keeps streaming the last frame, and the animations are driven by `millis()`, so a request costs a frame or two, never speed.
- **Power.** The LED board is powered from the Pico's 3V3 regulator. Stock fed ~3.6 V from the battery rail; at 3.3 V full white is ~300 mA, within what the Pico supplies. Never connect 5 V to P18.

## Repository layout

```
firmware/               PlatformIO project (arduino-pico): see src/*.h for module docs
  src/panel.cpp         PIO SPI link to the LED board (core 1, 50 Hz)
  src/ui.cpp, gfx.cpp   screens, notifications, 3x5 font, block digits, themes
  src/stream.cpp        UDP frame streaming (tools/stream.py sends)
  src/games.cpp         game screens: dispatch, shared GAME OVER
  src/snake.cpp, blocks.cpp, shooter.cpp, maze.cpp   the games, each with its AI
  src/icons.cpp         pixel icons (icons_gen.h is generated by tools/make_icons.py)
  src/ha.cpp            Home Assistant REST client
  src/web_server.cpp    web page + API (web_page.h is the page)
PROTOCOL.md             the internal mainboard <-> LED-board protocol
WIRING.md               pads, wiring, power
docs/REVERSE-ENGINEERING.md   how it was cracked, step by step
gifs/                   17 original animations (tools/make_starter_gifs.py, make_city_gifs.py, make_game_gifs.py)
tools/                  GIF/icon generators, decoders, grab.py, host/ (screen preview on a computer)
prototypes/micropython/ the first working frame sender and diagnostics (MicroPython)
tools/                  capture decoders (UART, SPI, frames -> PNG) + LogicAnalyzer settings
captures/               sample logic-analyzer captures to try the decoders on
```

## Credits

- [gusmanb/logicanalyzer](https://github.com/gusmanb/logicanalyzer): turned a spare Pico W into the 100 MS/s logic analyzer that decoded the link.
- [bitbank2/AnimatedGIF](https://github.com/bitbank2/AnimatedGIF): the GIF decoder.
- [earlephilhower/arduino-pico](https://github.com/earlephilhower/arduino-pico): the Arduino core.
- [RomRider/node-divoom-timebox-evo](https://github.com/RomRider/node-divoom-timebox-evo) and [d03n3rfr1tz3/hass-divoom](https://github.com/d03n3rfr1tz3/hass-divoom): the Bluetooth side of Divoom devices, where this started.

## License

[MIT](LICENSE). Divoom and Pixoo are trademarks of their owner, used only to say which device this is for. No Divoom code or firmware is included.
