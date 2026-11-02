# Changelog

Firmware versions are `FW_VERSION` in `firmware/platformio.ini`. The running
one is on the web page's SYSTEM tab and in `/api/state` (`version`). Settings
live in `/config.json` on LittleFS and survive every update below.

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
