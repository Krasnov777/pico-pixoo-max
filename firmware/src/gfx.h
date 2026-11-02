// 32x32 RGB canvas with a 3x5 pixel font, 6x10 block digits and weather icons.
// Everything is drawn in plain RGB; the theme (phosphor tint, scanlines) is
// applied afterwards by ui.cpp, so drawing code never thinks about colours
// beyond "bright", "dim" and the icon palettes.
#pragma once
#include <stdint.h>
#include "board_config.h"

struct RGB { uint8_t r, g, b; };

namespace col {
constexpr RGB BLACK{0, 0, 0},       WHITE{255, 255, 255}, DIM{90, 90, 90},  FAINT{40, 40, 40};
constexpr RGB YELLOW{255, 200, 0},  ORANGE{255, 120, 0},  BLUE{40, 120, 255};
constexpr RGB SKY{120, 190, 255},   GREY{150, 150, 160},  RED{255, 40, 30};
}

enum class Icon : uint8_t { None, Sun, Moon, PartSun, PartMoon, Cloud, Fog, Rain, Pour, Snow, Sleet, Storm, StormRain, Wind, Alert };

class Canvas {
public:
    static constexpr int W = PANEL_W, H = PANEL_H;
    uint8_t px[W * H * 3];

    void clear(RGB c = col::BLACK);
    void set(int x, int y, RGB c);
    RGB  get(int x, int y) const;
    void fill(int x, int y, int w, int h, RGB c);
    void hline(int x, int y, int w, RGB c) { fill(x, y, w, 1, c); }

    // 3x5 font, 1 px spacing. Lower case is drawn upper case; '*' is a degree sign.
    int  text(int x, int y, const char* s, RGB c);              // returns x after the text
    static int text_width(const char* s);
    void text_center(int y, const char* s, RGB c) { text((W - text_width(s)) / 2, y, s, c); }

    // 6x10 "PETSCII block" digit: the 3x5 glyph with every cell a 2x2 block.
    void big_digit(int x, int y, char d, RGB c);
    static constexpr int BIG_W = 6, BIG_H = 10;

    // 16x16 weather icon; `t` animates rain/snow/lightning.
    void icon(int x, int y, Icon i, uint32_t t);
};

Icon icon_for_condition(const char* ha_condition);
const char* short_condition(const char* ha_condition);   // "partlycloudy" -> "PARTLY"
const char* tiny_condition(const char* ha_condition);    // max 4 letters, for the clock: "CLDY"
