// Screens and effects. render() draws the current screen into a canvas,
// applies the theme (phosphor tint, scanlines) and returns it for the panel.
#pragma once
#include <stdint.h>
#include "gfx.h"

namespace ui {

enum class Boot : uint8_t { Starting, Connecting, Setup, Online };

void set_boot(Boot b, const char* info);   // info: hotspot name / IP, scrolled on the setup screen
void show(uint8_t screen);                 // jump to a settings::Screen now
void play_gif(const char* name, uint32_t for_ms);   // show one GIF now (e.g. from HA), then resume
uint8_t current();
const Canvas& render(uint32_t now_ms);     // ~25 fps from loop()
const Canvas& last();                      // what the panel shows, for the web page

// Test mode for power measurements: a solid colour (no theme), auto-off.
void set_test(RGB c, uint8_t brightness, uint32_t for_ms);
void clear_test();
bool test_active(uint8_t* brightness);

}  // namespace ui
