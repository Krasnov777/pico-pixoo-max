// Pixel icons in the spirit of Material Design Icons (generated into
// icons_gen.h by tools/make_icons.py): 16x16 weather + notification icons,
// 8x8 mini weather icons for the clock. Frames animate on their own.
#pragma once
#include <stdint.h>
#include "gfx.h"

struct IconDef;

namespace icons {
const IconDef* find(const char* name);                  // nullptr if unknown
void draw(Canvas& c, const IconDef* ic, int x, int y, uint32_t ms);
const IconDef* weather(const char* ha_condition);       // 16x16 for a HA weather condition
const IconDef* mini(const char* ha_condition);          // 8x8 for the clock, nullptr if none
int  count();
const char* name(int i);
bool is_notification(int i);                            // for the web page's list
}
