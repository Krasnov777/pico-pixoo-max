#!/bin/sh
# Builds tools/host/preview from the firmware sources (clang or g++, AddressSanitizer on).
# ArduinoJson comes from the PlatformIO build: run `pio run` in firmware/ once first.
set -e
H=$(cd "$(dirname "$0")" && pwd); F="$H/../../firmware"
${CXX:-c++} -std=c++17 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer \
  -include "$H/stub/Arduino.h" -I"$H/stub" -I"$F/src" -I"$F/.pio/libdeps/pixoo/ArduinoJson/src" \
  "$H/preview.cpp" "$F/src/ui.cpp" "$F/src/gfx.cpp" "$F/src/icons.cpp" "$F/src/settings.cpp" "$F/src/snake.cpp" "$F/src/blocks.cpp" "$F/src/shooter.cpp" "$F/src/games.cpp" -o "$H/preview"
echo "built $H/preview"
