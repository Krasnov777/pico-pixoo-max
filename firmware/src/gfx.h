// 32x32 RGB canvas with a 3x5 pixel font and 6x10 block digits (icons: icons.h).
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

class Canvas {
public:
    static constexpr int W = PANEL_W, H = PANEL_H;
    uint8_t px[W * H * 3];

    // Drawing outside the clip rectangle is dropped (rolling digits, sliding pages).
    void clip(int x, int y, int w, int h) { cx0 = x; cy0 = y; cx1 = x + w; cy1 = y + h; }
    void noclip() { cx0 = cy0 = 0; cx1 = W; cy1 = H; }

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

private:
    int cx0 = 0, cy0 = 0, cx1 = W, cy1 = H;
};

// a * k / 256, and a blend from a to b (k = 0..256)
inline RGB scale(RGB a, int k) { return {(uint8_t)(a.r * k >> 8), (uint8_t)(a.g * k >> 8), (uint8_t)(a.b * k >> 8)}; }
inline RGB mix(RGB a, RGB b, int k) {
    return {(uint8_t)(a.r + ((b.r - a.r) * k >> 8)), (uint8_t)(a.g + ((b.g - a.g) * k >> 8)), (uint8_t)(a.b + ((b.b - a.b) * k >> 8))};
}

const char* short_condition(const char* ha_condition);   // "partlycloudy" -> "PARTLY"
const char* tiny_condition(const char* ha_condition);    // max 4 letters, for the clock: "CLDY"
