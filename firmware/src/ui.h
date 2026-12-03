// Screens and effects. render() draws the current screen into a canvas,
// applies the theme (phosphor tint, scanlines) and returns it for the panel.
//
// Screens (settings::Screen): CLOCK (time, date, weather), CLIMATE (outside +
// rooms, temperature and humidity, one page each), GIFS and the games SNAKE, BLOCKS, SHOOTER, MAZE (games.h). Each has its own
// time in the rotation. Notifications (doorbell, door) are drawn on top.
#pragma once
#include <stdint.h>
#include "gfx.h"
#include "ha.h"

namespace ui {

enum class Boot : uint8_t { Starting, Connecting, Setup, Online, Safe };

void set_boot(Boot b, const char* info);   // info: hotspot name / IP, scrolled on the setup screen
void show(uint8_t screen);                 // jump to a settings::Screen now
void show_manual(uint8_t screen);          // jump and stay for its time, even if not in the rotation
void play_gif(const char* name, uint32_t for_ms);   // show one GIF now (e.g. from HA), then resume

// Notification overlay: animated icon, a word, pulsing border; full colour,
// shown on top of everything for the time set under notify.* in the settings.
void notify(ha::Event e);
void notify_clear();
bool notice_active();
uint8_t current();
const Canvas& render(uint32_t now_ms);     // every frame from loop()
const Canvas& last();                      // what the panel shows, for the web page

// Test mode for power measurements: a solid colour (no theme), auto-off.
void set_test(RGB c, uint8_t brightness, uint32_t for_ms);
void clear_test();
bool test_active(uint8_t* brightness);

}  // namespace ui
