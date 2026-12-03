# Changelog

Firmware versions are `FW_VERSION` in `firmware/platformio.ini`. The running
one is on the web page's SYSTEM tab and in `/api/state` (`version`). Settings
live in `/config.json` on LittleFS and survive every update below.

## 0.8.0

- **New game: MAZE**, a first-person maze drawn with a raycaster (textured stone walls, distance fog, floor and ceiling gradients). Every level is a new random maze with gold gems in some dead ends and a green exit door in the dead end furthest from the start; a time bar along the top. Gem = 1 point, exit = 5. Mazes grow from 6×6 to 10×10 cells. The computer plays with the right-hand rule and gets lost after 1–3 levels (a game ≈ 3 min). Human: ▲ steps forward, ◀ ▶ turn, ▼ turns around. New screen 6 in the rotation (30 s by default), `game=maze` on `/api/game`, a MAZE button on the GAMES tab.
- **SNAKE no longer gets stuck:** chasing its own tail could settle into a cycle where the apple never became safe, so the computer's game never ended (in a simulation: once in ~450 games, then forever, since the game pauses off-screen). After a few laps without an apple it now goes for the apple anyway, or crashes. 40 simulated hours: 4,235 games, no stalls.

## 0.7.5

- **Web page reworked:** every tab is a column of cards, and settings rows put the label on the left and the control on the right (stacked on phones).
  - **Header:** status chips for time, Wi-Fi signal, HA and panel link (highlighted when something is wrong), plus a banner in safe mode.
  - **LIVE:** the mirror next to a SHOW NOW card; the screen on the panel is highlighted.
  - **GAMES:** a SNAKE / BLOCKS / SHOOTER selector, the arrow pad and a score box (who is playing, SCORE, HI).
  - **DISPLAY:** cards for BRIGHTNESS (slider with its value, night window), LOOK and ROTATION (with the full cycle length).
  - **GIFS:** PLAYBACK first, then a LIBRARY card with a used/free meter.
  - **SYSTEM:** jump buttons for STATUS, HOME ASSISTANT, ROOMS, NOTIFICATIONS, TIME, WI-FI and DEVICE. Outside temperature/humidity show their current values.
  - **Save bar:** a Discard button next to Save, and a warning before leaving with unsaved changes.
- `/api/state` reports `screen` (the screen on the panel).

## 0.7.4

- **Tabs regrouped:** the brightness slider moved to DISPLAY; HOME ASSISTANT, TIME and NETWORK are now sections of the SYSTEM tab (old `#ha`/`#time`/`#net` links open SYSTEM). The tabs are LIVE, GAMES, DISPLAY, GIFS, SYSTEM.

## 0.7.3

- **LIVE tab:** the notification test buttons are gone; LIVE is now the mirror, screen buttons and brightness. `POST /api/notify` still works for testing from a script.

## 0.7.2

- **GAMES tab:** the game picker, the arrow pad and the keyboard controls moved from LIVE to their own tab, which has no panel mirror (watch the panel itself). LIVE is back to the mirror, screen buttons, brightness and the notification test, and its mirror no longer pauses.

## 0.7.1

- The LIVE tab's panel mirror pauses while you play a game from the page (it showed 10 fps before). Every `/api/frame` costs the device time it needs for the game. The mirror shows PLAYING / watch the panel, and comes back 20 s after the last key.

## 0.7.0

- **Streaming:** live 32×32 frames from a computer over UDP (`tools/stream.py`: a test pattern, a GIF, or anything ffmpeg can read: video, webcam, a region of the screen). `POST /api/stream` hands out a random session token that every packet must carry. Frames take over the panel while they arrive (notifications stay on top), 1.5 s without one and the rotation is back. `/api/state` shows `streaming`. Measured at 25 fps from the Mac across VLANs.
- `dungeon` GIF (`tools/make_game_gifs.py`): a first-person walk around a torch-lit stone corridor, rendered by a small raycaster, with an original one-eyed slime zapped by a crystal blaster (35.8 KB).

## Unreleased

- Default rotation times: clock 60 s, climate 30 s, GIFs 60 s, each game 30 s (all were 60 s). Saved settings keep their own times.

## 0.6.0

- **Two more game screens, BLOCKS and SHOOTER** (in the rotation by default at 60 s each; the rotation now has six screens). Like SNAKE, the device plays them itself and you can take over from the web page.
  - **BLOCKS:** randomly generated shapes of 1–4 cells fall into a 10×15 well of 2×2 cells, with the next shape and the score on the right; full rows flash and clear (1/3/5/8 points).
    - AI: tries every rotation and column, scores height, holes, bumpiness and rows, and steers the shape there. After 25–65 shapes it drops them anywhere.
    - Human: ◀ ▶ move, ▲ turns (nudging off walls), ▼ drops; a faint preview shows where the shape will land; it speeds up with the score.
  - **SHOOTER:** a ship over a three-speed scrolling starfield. Drones wobble and shoot back (1 point), rocks take two hits (2), zig-zaggers are fast (3). Explosions are particles. The waves get denser and faster. Three lives with blinking invulnerability.
    - AI: dodges what is about to hit it, otherwise lines up under the lowest enemy; after 30–110 s it gets sloppy.
    - Human: ◀ ▶ move, ▲ rapid fire for 3 s, ▼ stops; the ship fires on its own.
- `games.h`: one interface for all games. `/api/game?game=snake|blocks|shooter&dir=`; taking one over hands the others back to the AI; `/api/state` reports `game.playing`. LIVE tab: a game picker with per-game hints. Holding a key repeats moves in BLOCKS and SHOOTER.
- A game's clock only runs while its screen is shown, so games pause instead of being simulated in the background.
- Both games: ~9 KB of flash, ~1.5 KB of RAM. Image 634 KB (420 KB gzip).

## 0.5.1

- SNAKE: a brighter, more strongly pulsing apple, so it stands out in the phosphor themes too.

## 0.5.0

- **SNAKE screen** (fourth screen, in the rotation by default at 60 s): a live snake game on a 15×15 board of 2×2-pixel cells, drawn in half-cell steps.
  - The device plays it itself: shortest path to the apple, as long as it can still reach its own tail afterwards. After a random 12–36 apples it gets careless and crashes. Then GAME OVER and the score.
  - **Playable from the web page:** an arrow pad on the LIVE tab (and the keyboard arrows / WASD) calls `POST /api/game?dir=`, which hands the snake to you. The border turns blue, and it starts slow and speeds up with each apple. The screen stays up while you play. The mirror refreshes at 10 fps while you play. 15 s without input: the computer plays again. The best score since boot is shown as HI.
  - All game state is static (~1.5 KB of RAM); the code is ~6 KB of flash.
- Compressed OTA: `gzip -9` the image (625 KB → 414 KB); the bootloader unpacks it.

## 0.4.4

- **Custom colour theme:** a fifth theme (`display.theme` 4) tints the clock, climate and boot screens in a colour picked on the DISPLAY tab (`display.color`, `"#rrggbb"`). The panel previews the colour as you pick, and it's saved right away. GIFs and notifications keep their own colours.

## 0.4.3

Screens reworked; notifications cut down to the doorbell and the door. Settings from 0.3 are migrated at the first start (the four sensors become rooms). The screen rotation starts at 60 s for each screen.

- **Three screens, each with its own time and on/off** (`display.rotation[{on,s}]`, DISPLAY tab), replacing the five screens with one shared dwell time:
  - **Clock:** the block digits roll like an odometer when they change (right to left), the colon breathes, and a sub-pixel seconds comet sweeps a faint track. Weather band: animated 8×8 icon, outside temperature, then condition and humidity taking turns with a rolling line.
  - **Climate** (replaces OUTSIDE, WEATHER and SENSORS): one page for outside and one per room. A thermometer fills to the temperature and a water drop to the humidity, with a little wave on top; the readings roll in digit by digit; the pages slide. Rooms have a label, a temperature sensor and an optional humidity sensor (`ha.rooms`); outside humidity is `ha.hum` (or the weather entity's).
  - **GIFs:** the next GIF every `gif_s` while the screen is up; skipped when there are none.
- **Rendering at 50 fps** (was 25), the panel's own refresh rate.
- **Notifications: doorbell and door only, from HA directly.** The device polls the two binary sensors (`notify.bell`, every 2 s; `notify.door`, every 3 s) and reacts to clean off→on / on→off changes. There are no HA automations, and no false alarm after an HA restart. The text is VISITOR, OPEN or CLOSED; the times are `notify.bell_s` and `notify.door_s`; `notify.closed` turns CLOSED off. `/api/notify` is now `?event=doorbell|open|closed` (for testing). The other 12 notification icons, free text and custom colours are gone; new `door-open` and `door-closed` icons.
- **Safe mode:** four quick restarts in a row bring up only Wi-Fi, web and OTA (a counter in reset-surviving RAM), so a broken build can be replaced over the air. A UDP keep-alive to the gateway runs every 10 s in safe mode.
- HA: a quick first round after boot or a settings change; 10 s retry when HA is unreachable (was 60 s); `/api/state` shows the last request time (`ha_ms`), the room readings and `safe_mode`.
- Fixed: `gif_s` above 255 overflowed (the limit is now 250).
- `tools/host/`: a host preview that builds the real screen code for the computer (fake HA and clock, AddressSanitizer) and renders contact sheets. 0.4 was developed with it, OTA only.

## 0.3.2

- **Fixed: the panel froze after a notification with scrolling text.** The scroll buffer was a 3 KB canvas on core 0's 8 KB stack; the overflow corrupted the frame-buffer lock and core 1 (the panel link) hung forever. Wi-Fi updates then failed too, because a flash write has to pause core 1. The buffer is static now.
- **Core-1 watchdog:** if no frame goes out for 3 s, the device reboots instead of freezing.
- The SPI end-of-transfer wait is bounded (FIFO empty + one byte time) instead of waiting for a stall flag.

## 0.3.1

- Car icon redrawn (tyres under the body), brighter notification border.
- `POST /api/screen?n=` holds the screen for one dwell time even if it isn't in the rotation (previews).

## 0.3.0

- **Notifications:** `POST /api/notify?icon=&text=&s=[&color=]` shows a full-screen animated icon with a pulsing border and a scrolling text line, over everything. During a notification the panel is at least at half brightness, so a doorbell is seen at night. `?clear=1` ends it. `GET /api/icons` lists the icons. A NOTIFY TEST panel is on the LIVE tab.
  - 14 notification icons: doorbell, bell, washer, mail, package, phone, alert, car, door, timer, motion, trash, message, check. The firmware adds per-icon motion: ringing shake, bounce, drive-in, spin vibration, walking.
- **Weather icons:** animated 16×16 pixel icons in the spirit of Material Design Icons for all 15 HA weather conditions, replacing the procedural ones. 8×8 mini icons on the clock replace the 4-letter condition.
- Icons are generated by `tools/make_icons.py` into `firmware/src/icons_gen.h` (4-bit indexed, ~11 KB of flash, no LittleFS space).

## Unreleased (content)

- `snake` (`tools/make_game_gifs.py`): a self-playing snake game. `gif32.write_gif(..., diff=True)` stores only the changed rectangle per frame (8.5 KB instead of 25 KB); the device plays such GIFs as usual.
- Twelve original city animations in `gifs/` (`tools/make_city_gifs.py`): `panelka-night`, `panelka-snow`, `snow-street`, `cyber-rain`, `synthwave`, `neon-open`, `sky-traffic`, `cyber-eye`, `data-rain`, `data-rain-sl`, `rooftop-cat`, `vending`. All loop seamlessly.
- `tools/gif32.py`: converts any animated GIF into a cropped 32×32 one (square crop, area-average scaling, frame thinning, real LZW). `tools/contact_sheet.py` for previews.

## 0.2.1

- **GIF space was 0 after any OTA update.** The arduino-pico OTA loader applies the staged `firmware.bin` (~600 KB) at boot but never deletes it from LittleFS. The firmware now removes the leftover at startup. `/api/gifs` also reports `fs_total` / `fs_used`.

## 0.2.0

- **GIF mode.** A new **GIFS** screen plays animated GIFs from LittleFS (`/gif/*.gif`): one per visit (`display.gif_s`, default 15 s), the next one on the next visit. Full colour unless `display.gif_tint`.
  - Any GIF up to 480×480 is scaled to 32×32 on the device (nearest pixel centre), so Divoom's 320×320 exports work. Decoder: [bitbank2/AnimatedGIF](https://github.com/bitbank2/AnimatedGIF).
  - Web page: **GIFS** tab with drag-and-drop upload, previews, play and delete.
  - About 350 KB for GIFs; 650 KB of LittleFS stays free for OTA.
  - API: `GET/POST /api/gifs` (list / multipart upload, `?name=` optional), `GET /api/gifs/file?name=`, `POST /api/gifs/delete?name=`, **`POST /api/gifs/play?name=&s=`** (show one GIF now, e.g. from a Home Assistant automation, then the rotation resumes).
  - Four original starter animations in `gifs/` (fire, heart, blob, plasma), made by `tools/make_starter_gifs.py` (no dependencies).
- New settings `display.gif_s` and `display.gif_tint` (defaults applied automatically). `display.screens` gains bit 4 (GIFS).

## 0.1.4

- **Host/Origin guard:** every route answers 403 unless `Host` is the device's IP, hotspot IP or host name (DNS-rebinding guard). POSTs whose `Origin` names another site are refused (CSRF guard: the browser would otherwise replay the cached Basic-auth login).

## 0.1.3

- **OTA fixed:** the whole upload runs inside `ArduinoOTA.handle()`, so the watchdog is now fed from `onStart` / `onProgress`. Before, uploads died at 30–60 %. Reminder: arduino-pico OTA listens on UDP **2040**.
- **Test mode** `POST /api/test?p=white|red|green|blue|off&b=0..30`: a solid colour, no theme, auto-off after 2 min. Used for power measurements (≈1.5 W full white at max).

## 0.1.2

- Clock layout: centred `SU 1 NOV` date line, and a 4-letter condition next to the temperature (`CLDY`, `RAIN`, …).

## 0.1.1

- **Sensor values printed as `°C` only.** arduino-pico's newlib-nano `printf` has no `%f`. Numbers are now formatted with integer maths.
- Sensors screen: 4-letter labels, `20°` instead of `20°C`, so label and value fit in 32 px.

## 0.1.0

- First release:
  - PIO-SPI link to the LED board on core 1;
  - screens: clock / outside / weather / sensors, with phosphor themes, scanlines and a CRT wipe;
  - Home Assistant REST client;
  - first-boot hotspot with captive DNS, web page with Basic auth, NTP + POSIX TZ, OTA.
- **No mDNS:** `MDNS.begin()` hung core 0 right after the Wi-Fi join (found with the on-panel `HANG <stage>` detector).
- 20 s hardware watchdog. Wi-Fi join retried 3× before the setup hotspot opens, and never after the first successful join.
