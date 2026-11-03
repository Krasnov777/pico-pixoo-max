# Reverse-engineering the Divoom Pixoo-Max, step by step

> From "can I show my own images on it?" to a Pico W driving the bare LED board with Home Assistant data, in three evenings (2026-10-30 → 11-01), using only parts already on the shelf. This note keeps the order, the reasoning, the dead ends and the tools, so each step can be repeated.
> Results: [PROTOCOL.md](../PROTOCOL.md) (protocol), [WIRING.md](../WIRING.md) (pads), [`firmware/`](../firmware/) (the firmware).

---

## Phase 1: research (what can we already do?)

1. **Look for existing work.**
   - The Pixoo-Max is **Bluetooth Classic only** (RFCOMM/SPP); it has no Wi-Fi, unlike the Pixoo-64.
   - The community route is `hass-divoom` (HA custom integration, device type `pixoomax`) plus the `esp32-divoom` Bluetooth proxy on a classic ESP32 (an ESPHome BLE proxy can't do Classic BT).
   - The public protocol docs (RomRider's Timebox Evo `PROTOCOL.md`) cover the Bluetooth app protocol.
2. **Three options were noted:**
   - use the BT proxy;
   - write our own BT client;
   - a hardware mod.

   The hardware path was chosen to get rid of Bluetooth entirely.

## Phase 2: teardown and part identification

3. **Open it up.** Two boards joined by a 14-pin flat cable (FFC):
   - the **MainBoard REV1-2-1** (L-shaped, USB-C, PCB antenna);
   - the **LEDBoard REV1-2** (32×32 LEDs at the front, driver ICs at the back).

   Plus a 5000 mAh LiPo (removed; unplug it before working inside).
4. **Read chip markings from photos.** The first photos were too low-resolution. Close-ups at an angle with raking light made the laser markings readable. Cropping and upscaling with `sips` also helped.
   - Mainboard: **Anyka AK1052** (BT 5.0 audio SoC: proof there's no Wi-Fi), 25Q128 16 MB SPI flash, D8563 RTC.
   - LED board: **GigaDevice GD32F330G8** with **exposed SWD pads**, 2× Chipone ICN74HC245, 4× ICN2012 row drivers, 12 column drivers, a 3.3 V LDO.
   - ➜ **Key insight:** the LED board has **its own MCU**, so the cable carries an MCU-to-MCU link, not raw LED-driver signals. That turned "write an LED scanning driver" into "copy a message format".
5. **Prove the boards work alone.** With every cable unplugged except the FFC, USB-C power on the mainboard still showed images. So the FFC carries **both power and data**, and the battery is irrelevant.

## Phase 3: measuring the cable with a multimeter

6. **DC voltage on all 14 pins** (stock firmware running, black probe on GND). A DC meter averages, so the readings sort pins into groups:
   - steady 3.2–3.6 V: power, or signals idling high;
   - 2.2 V: busy signals;
   - tens of mV: ground, or signals that are mostly low.
7. **Continuity ("beep") mode, unpowered:**
   - 3 GND pins (2, 3, 12);
   - pin 14 (3.6 V) isolated → the only power input;
   - pins 4, 5, 7, 8 not connected to each other → individual signals, not a rail.
8. **Mapped every FFC pin to a test pad** on the LED board (`P3…P18`, `RX0`, `MARK3`). The pads are big enough to solder; the 0.5 mm FFC legs aren't. The label **`RX0`** was the first protocol hint: a UART.
9. **Hz mode failed** (meter reads 0): the signals are too fast. A logic analyzer was needed.

## Phase 4: a free logic analyzer

10. **No purchase: a Raspberry Pi Pico W from stock became a 24-channel, 100 MS/s logic analyzer** with gusmanb **LogicAnalyzer** (Pico W non-WiFi UF2, GP0↔GP1 jumpered for triggers, CH n = GPIO n+1).
    - The macOS app is unsigned and macOS killed it (exit 137) → ad-hoc signing with `codesign --force -s -`.
    - Its **CLI `TerminalCapture`** takes a JSON `.tcs` settings file (format read from the GitHub source) and writes CSV. That made captures scriptable: capture, decode in Python, repeat, with no export steps.
    - Gotcha: a **charge-only micro-USB cable** looked like a dead Pico. Swapping the cable fixed it.
11. **Wiring:** 10 signal pads + GND → Pico GP2–GP11. The 3.6 V pad was never connected (Pico inputs are 3.3 V only).

## Phase 5: decoding the link

12. **Overview capture (1 MHz, 61 ms):** everything repeats every **20 ms (50 Hz)**.
    - `RX0`: UART-shaped pulses of ~8.7 µs → **115200 baud**. Decoded as `AA 04 00 10 7E 78 68 78 BB`: a status message from the LED board.
    - P11 / P10 / P9 burst together for ~1.7 ms per frame → **chip select / clock / data**.
13. **Fast capture (20 → 100 MS/s):** the clock is **~33 MHz**, SPI mode 0, MSB first. Edge counting showed **4096 clocks = 512 bytes per CS window**.
14. **First decode:**
    ```
    AA | FB 01 | 20 7F 00 0C | 00 00 | 502 bytes of RGB | BB
    ```
    The offset field counted up 0, 502, 1004…, so the bytes were raw **RGB888**.
15. **Burst-mode capture** of only CS/CLK/DATA (3 channels = deeper buffer) caught all **7 packets of one frame**: 6 × 512 B, plus 1 × 128 B carrying the last 60 pixel bytes. 3072 bytes = **32×32×3**. Rebuilt into a PNG ([first-decoded-frame.png](images/first-decoded-frame.png)): a recognisable pixel-art image. Protocol cracked.
    - At 100 MS/s a 33 MHz clock is borderline. Occasionally one clock is missed and a packet is bit-shifted, so the decoder skips damaged packets.
16. **Solid red** in the app → `FF 00 00` everywhere → **R, G, B order** confirmed.

## Phase 6: the brightness hunt (and its dead ends)

17. **Hypothesis 1: header byte 4.** It changed between captures (`7F`, `33`, `5A`, `45`…), but also with the **same** image and brightness ➜ it's a **frame sequence number**. Bytes 5–6 `00 0C` = **3072**, the frame size.
18. **Hypothesis 2: pixel values scaled.** Solid red stayed `FF 00 00` at both minimum and maximum ➜ no.
19. **Hypothesis 3: a separate line.** Edge-triggered "traps" on P14 and P15 while dragging the slider never fired. A 90 s loop of all-channel captures showed **no activity** on any static line ➜ no.
20. **Hypothesis 4: an analog voltage** on pins 1, 13 or 14. The multimeter showed no change between min and max ➜ no.
21. **Found it in the padding.** The last 128-byte transfer packs **more messages after the frame tail**:
    ```
    … BB | AA 01 00 01 1E BB | AA 01 00 10 00 BB | AA 29 00 21 00×41 BB
    ```
    That gives the general format `AA | len u16 | cmd | data[len] | BB`. **cmd `0x01` = brightness** (0x00 at min … 0x1E at max). `0x10` and `0x21` are unknown and always zero.
    - Lesson: when a value isn't where you expect, **dump the whole transfer, padding included**.

## Phase 7: driving the panel without the mainboard

22. **Power-up puzzle.** Pico 3V3 → P18 gave 3.3 V on the cable, but the LED board's `3V3` pad stayed **0 V**.
    - A P3 jumper (1 kΩ pull-down + 2.2 V while running looked like an enable) didn't help.
    - A ribbon re-seat (a real issue too) didn't help either.
23. **No-solder fix:** MicroPython on the Pico drove **P14/P15 high** through the existing analyzer wires ➜ the LED board woke up. Its UART started answering. **P14/P15 = power enable.**
24. **First frame of our own:** a MicroPython sender ([`prototypes/micropython/sender.py`](../prototypes/micropython/sender.py)) with a 2-instruction **PIO SPI** at 4 MHz (the GD32 doesn't need 33 MHz), the exact 7-transfer layout, 50 Hz.
    - At brightness 0 it looked dark; at 30 it showed the test pattern. Border and corner colours confirmed the orientation (pixel 0 = top-left, row-major).
    - The GD32's UART reply after each frame is a free **"frame accepted" check**.
25. **The mainboard was unplugged for good.** The Pico wires sit on the LED board's pads, so there's no second SPI master.

## Phase 8: custom firmware

26. **arduino-pico (C++, PlatformIO)**, styled after the author's [PET-PC](https://github.com/Krasnov777/esp32-pet-pc):
    - core 1 streams frames (PIO SPI, double buffer under a mutex);
    - core 0 does Wi-Fi with a first-boot hotspot, the retro CRT web page, the HA REST client with a token, NTP, OTA and rendering;
    - screens: block-digit clock, outside, weather (animated 16×16 icons), sensors; phosphor themes and scanlines.
27. **Freeze right after joining the home Wi-Fi** (the setup hotspot worked).
    - Serial went silent on *both* cores: core 1's prints block when core 0 (which services USB) is dead.
    - Fix for the diagnosis: an **on-panel hang detector**. Core 1 paints `HANG <stage>` when core 0 stops looping. It showed **`HANG MDNS`**: `LEAmDNS` `MDNS.begin()` hangs on this setup.
    - mDNS removed (`.local` doesn't cross VLANs anyway), `ArduinoOTA.begin(false)`, a 20 s hardware watchdog added, and the Wi-Fi join retried 3× before the hotspot opens.
28. **Home Assistant:** a long-lived token from a dedicated non-admin HA user. Entities: an outside-temperature sensor, a weather entity and four indoor sensors.
    - Bug: sensor values showed only `°C`. The Pico's **newlib-nano printf has no `%f`**, so numbers are now formatted with integer maths.
29. **OTA** failed at 30–60 %. arduino-pico OTA uses **UDP 2040** (espota's default is 8266), and the upload runs inside `ArduinoOTA.handle()`, so the watchdog killed it. Fixed by feeding the watchdog in `onProgress` (0.1.3).
30. **Power test** via a `/api/test` white mode: ~1 W normal, ~1.5 W full white at max (5 V USB). The Pico's 3V3 rail copes (~300 mA worst case), so no extra regulator.

## Phase 9: living with it

31. **GIF mode** (0.2): AnimatedGIF from LittleFS, any GIF up to 480 px scaled to 32×32 on the device. The first OTA had left its ~600 KB staging image in LittleFS, so GIF space was 0; the firmware now deletes it at boot.
32. **Notification freeze** (0.3.2): a 3 KB canvas on core 0's 8 KB stack overflowed into the frame-buffer lock, and core 1 hung. The web page kept answering; only the frame counter stood still. It also broke OTA, because flash writes have to pause core 1. Fixed with a static buffer and a core-1 watchdog.
33. **Screens reworked, OTA only** (0.4): with the panel back in place and no USB cable at hand, every change went over Wi-Fi. Three things made that safe:
    - a **host preview** (`tools/host/`) that runs the real screen code on the computer under AddressSanitizer and renders contact sheets;
    - a **safe mode** that starts only Wi-Fi, web and OTA after four quick restarts in a row (a counter in RAM that survives a reset);
    - forcing safe mode on purpose before relying on it. That test found two bugs: an idle Pico W dropping off the network, and `WiFi.ping()` blocking until the watchdog fired. An OTA upload still got through during that reboot loop, because the upload runs inside `ArduinoOTA.handle()` with the watchdog fed.
34. **Doorbell and door without HA automations:** HA history showed the Reolink visitor sensor stays on ~15 s and the door contact ≥ 4 s, so polling every 2–3 s catches every event. It was tested end to end with a temporary HA state entity.

---

## Tools that made it possible

| Tool | Role |
|---|---|
| Multimeter (DC, continuity, Hz) | pin classification, pad mapping |
| Pico W + gusmanb LogicAnalyzer + `TerminalCapture` CLI | 100 MS/s captures to CSV, scriptable |
| Python decoders ([`tools/`](../tools/)) | UART, SPI, burst frames → PNG, loop scans |
| MicroPython + `mpremote` | fast hardware experiments without soldering |
| PlatformIO arduino-pico | final firmware, USB flashing without BOOTSEL |
| `sips`, photo crops | reading chip markings |

## Lessons worth keeping

- **Find out who does the work.** The LED board's own MCU made this a message-format job, not an LED-timing job.
- **Classify pins cheaply first:** DC average, continuity, then the analyzer.
- **Decode whole transfers, padding included.** The brightness was hiding there.
- **Change one variable per capture** (solid colour, min/max brightness) and diff the bytes.
- **Use the device as its own debug display** when the debug channel dies with the fault.
- **A tight budget is a design input:** the Pico was the analyzer, the test bench and the final controller.
