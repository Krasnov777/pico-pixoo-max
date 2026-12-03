// HTTP server: the config page and a small JSON API, all behind HTTP Basic
// auth (WEB_USER / WEB_PASSWORD from secrets.h).
//   GET  /               page            GET  /api/state    status
//   GET  /api/config     settings        POST /api/config   merge + save
//   GET  /api/frame      panel as hex    POST /api/screen?n=
//   POST /api/brightness?v=              POST /api/ha/test
//   POST /api/notify?event=doorbell|open|closed (test) or ?clear=1
//   POST /api/stream (UDP frame streaming session, see stream.h)
//   POST /api/game?game=snake|blocks|shooter|maze&dir=up|right|down|left (play)
//   /api/gifs...  (library, upload, play)  POST /api/test (power test)
//   POST /api/restart    POST /api/reset
#pragma once
#include <functional>
#include <stdint.h>

namespace web {
void begin(std::function<void(uint8_t changed)> on_change);
void loop();
uint32_t last_request_ms();
void set_safe_mode(bool on);              // reported in /api/state
}
