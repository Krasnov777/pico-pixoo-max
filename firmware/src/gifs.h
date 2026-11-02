// GIF animations stored on LittleFS (/gif/*.gif), uploaded from the web page.
// Any square-ish GIF up to 480 px wide is scaled to 32x32 (nearest pixel
// centre), so 32x32 pixel art and Divoom's 320x320 exports both work.
#pragma once
#include <stdint.h>
#include <ArduinoJson.h>
#include "gfx.h"

namespace gifs {

constexpr size_t OTA_RESERVE = 650 * 1024;  // LittleFS space kept free for OTA staging
constexpr int    MAX_FILES   = 40;

void begin();

// Playback (core 0, from ui::render): open the next/named GIF, then advance it.
bool start(const char* name);      // nullptr / "" = next in the list; false if none
void stop();
void render(Canvas& out, uint32_t now_ms);
const char* current();
bool any();

// Library management (web server)
void   list(JsonArray out);        // [{name,size}]
size_t budget_left();              // bytes still allowed for GIFs
bool   remove(const char* name);
bool   valid_name(const char* name);
String path(const char* name);     // "/gif/<name>.gif"
bool   check(const char* name, int* w, int* h);   // is it a GIF we can play?

}  // namespace gifs
