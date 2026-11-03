// Live 32x32 streaming from a computer (tools/stream.py): video, a screen
// region, a game running elsewhere. A session starts with an authenticated
// POST /api/stream, which returns a random token; frames then come as UDP
// packets to STREAM_PORT, three per frame:
//   "PXS1" | token[8] | seq u16 LE | chunk u8 | chunks u8 | RGB bytes (1024 per chunk)
// While frames arrive they replace the screens (notifications still show on
// top); 1.5 s without a frame and the rotation is back.
#pragma once
#include <stdint.h>

namespace stream {

constexpr uint16_t PORT = 7777;

void begin();                     // after WiFi is up
void loop();                      // core 0: read pending packets
const char* start();              // new session, returns the token (16 hex chars)
void stop();
bool active(uint32_t now_ms);     // a frame arrived recently
const uint8_t* frame();           // the last complete frame (32*32*3)
uint32_t frames();                // frames received in this session

}  // namespace stream
