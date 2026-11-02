// LED-board link: streams the frame buffer to the GD32 over PIO-SPI at 50 Hz,
// the way the stock Anyka mainboard did (PROTOCOL.md). Runs on core 1;
// present() / set_brightness() / set_power() are safe to call from core 0.
#pragma once
#include <stdint.h>

namespace panel {

void begin();                            // core 1: pins, PIO, power on
void loop();                             // core 1: send a frame every 20 ms

void present(const uint8_t* rgb);        // 32*32*3 bytes, row-major from top-left, R G B
void set_brightness(uint8_t level);      // 0..PANEL_BRIGHT_MAX
void set_power(bool on);                 // off = enable lines low, LED board unpowered
bool powered();

uint32_t frames_sent();
bool     link_ok();                      // GD32 answered within the last second

}  // namespace panel
