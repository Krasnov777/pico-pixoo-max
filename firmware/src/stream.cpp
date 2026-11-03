#include "stream.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <string.h>

namespace stream {
namespace {

constexpr int FRAME = 32 * 32 * 3, CHUNK = 1024, HDR = 4 + 8 + 2 + 1 + 1;
constexpr uint32_t ACTIVE_MS = 1500, SESSION_MS = 60000;   // a token dies a minute after its last frame

WiFiUDP udp;
bool up = false;
uint8_t token[8];
bool have_token = false;
char token_hex[17];
uint8_t pkt[HDR + CHUNK];
uint8_t building[FRAME], ready[FRAME];
uint16_t cur_seq = 0;
uint32_t last_frame_ms = 0, last_pkt_ms = 0, count = 0;

}  // namespace

void begin() {
    if (up) return;
    up = udp.begin(PORT);
}

const char* start() {
    for (int i = 0; i < 8; i++) token[i] = (uint8_t)rp2040.hwrand32();
    for (int i = 0; i < 8; i++) sprintf(token_hex + i * 2, "%02x", token[i]);
    have_token = true;
    last_pkt_ms = millis();
    count = 0;
    return token_hex;
}

void stop() { have_token = false; last_frame_ms = 0; }

void loop() {
    if (!up) return;
    for (int n = 0; n < 8; n++) {                        // a few packets per loop, never block
        int len = udp.parsePacket();
        if (len <= 0) return;
        if (len < HDR || len > (int)sizeof(pkt)) { udp.flush(); continue; }
        udp.read(pkt, len);
        if (!have_token || memcmp(pkt, "PXS1", 4) || memcmp(pkt + 4, token, 8)) continue;
        uint16_t seq = pkt[12] | pkt[13] << 8;
        uint8_t chunk = pkt[14], chunks = pkt[15];
        int off = chunk * CHUNK, n_bytes = len - HDR;
        if (chunks == 0 || off + n_bytes > FRAME) continue;
        if (seq != cur_seq) cur_seq = seq;               // a new frame begins (late chunks are just overwritten)
        memcpy(building + off, pkt + HDR, n_bytes);
        last_pkt_ms = millis();
        if (chunk == chunks - 1) {                       // last chunk: the frame is complete
            memcpy(ready, building, FRAME);
            last_frame_ms = millis();
            count++;
        }
    }
    if (have_token && millis() - last_pkt_ms > SESSION_MS) have_token = false;
}

bool active(uint32_t now) { return have_token && last_frame_ms && now - last_frame_ms < ACTIVE_MS; }
const uint8_t* frame() { return ready; }
uint32_t frames() { return count; }

}  // namespace stream
