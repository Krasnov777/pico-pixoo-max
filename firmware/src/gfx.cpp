#include "gfx.h"
#include <string.h>

namespace {

// 3x5 glyphs as five octal digits, one per row (top first), bit 2 = left column.
uint16_t glyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    switch (ch) {
        case '0': return 075557; case '1': return 026227; case '2': return 071747; case '3': return 071717;
        case '4': return 055711; case '5': return 074717; case '6': return 074757; case '7': return 071222;
        case '8': return 075757; case '9': return 075717;
        case 'A': return 025755; case 'B': return 065656; case 'C': return 034443; case 'D': return 065556;
        case 'E': return 074647; case 'F': return 074644; case 'G': return 034553; case 'H': return 055755;
        case 'I': return 072227; case 'J': return 011152; case 'K': return 055655; case 'L': return 044447;
        case 'M': return 057755; case 'N': return 065555; case 'O': return 025552; case 'P': return 065644;
        case 'Q': return 025563; case 'R': return 065655; case 'S': return 034216; case 'T': return 072222;
        case 'U': return 055557; case 'V': return 055552; case 'W': return 055775; case 'X': return 055255;
        case 'Y': return 055222; case 'Z': return 071247;
        case '.': return 000002; case ':': return 002020; case '-': return 000700; case '+': return 002720;
        case '%': return 051245; case '/': return 011244; case '*': return 025200; case '?': return 071202;
        case '!': return 022202; case '_': return 000007; case '=': return 007070; case ',': return 000012;
        case '\'': return 022000; case '(': return 012221; case ')': return 042224;
        default:  return 0;
    }
}

}  // namespace

void Canvas::clear(RGB c) { for (int i = 0; i < W * H; i++) { px[i * 3] = c.r; px[i * 3 + 1] = c.g; px[i * 3 + 2] = c.b; } }

void Canvas::set(int x, int y, RGB c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t* p = px + (y * W + x) * 3;
    p[0] = c.r; p[1] = c.g; p[2] = c.b;
}

RGB Canvas::get(int x, int y) const {
    if (x < 0 || y < 0 || x >= W || y >= H) return col::BLACK;
    const uint8_t* p = px + (y * W + x) * 3;
    return {p[0], p[1], p[2]};
}

void Canvas::fill(int x, int y, int w, int h, RGB c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) set(i, j, c);
}

int Canvas::text(int x, int y, const char* s, RGB c) {
    for (; *s; s++) {
        if (*s == ' ') { x += 3; continue; }
        uint16_t g = glyph(*s);
        for (int r = 0; r < 5; r++) {
            uint8_t row = (g >> (12 - r * 3)) & 7;
            for (int k = 0; k < 3; k++)
                if (row & (4 >> k)) set(x + k, y + r, c);
        }
        x += (*s == '.' || *s == ':' || *s == '\'' || *s == '!' || *s == ',') ? 2 : 4;
    }
    return x;
}

int Canvas::text_width(const char* s) {
    int w = 0;
    for (; *s; s++) w += (*s == ' ') ? 3 : (*s == '.' || *s == ':' || *s == '\'' || *s == '!' || *s == ',') ? 2 : 4;
    return w > 0 ? w - 1 : 0;
}

void Canvas::big_digit(int x, int y, char d, RGB c) {
    uint16_t g = glyph(d);
    for (int r = 0; r < 5; r++) {
        uint8_t row = (g >> (12 - r * 3)) & 7;
        for (int k = 0; k < 3; k++)
            if (row & (4 >> k)) fill(x + k * 2, y + r * 2, 2, 2, c);
    }
}

// ── weather icons ───────────────────────────────────────────────────────────
namespace {

const char* const CLOUD[] = {   // 14x7
    "....WWWW......",
    "..WWWWWWW.....",
    ".WWWWWWWWWWW..",
    "WWWWWWWWWWWWW.",
    "WWWWWWWWWWWWWW",
    "WWWWWWWWWWWWWW",
    ".WWWWWWWWWWWW.",
};

void bitmap(Canvas& cv, int x, int y, const char* const* rows, int h, RGB c, RGB edge) {
    for (int j = 0; j < h; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] == 'W') {
                bool top = j == 0 || rows[j - 1][i] != 'W';
                cv.set(x + i, y + j, top ? edge : c);
            }
}

void sun(Canvas& cv, int cx, int cy, int r) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + 1) cv.set(cx + dx, cy + dy, col::YELLOW);
    int d = r + 2;
    for (int k = 0; k < 2; k++) {
        cv.set(cx, cy - d - k, col::ORANGE); cv.set(cx, cy + d + k, col::ORANGE);
        cv.set(cx - d - k, cy, col::ORANGE); cv.set(cx + d + k, cy, col::ORANGE);
    }
    int e = (d * 7) / 10 + 1;
    cv.set(cx - e, cy - e, col::ORANGE); cv.set(cx + e, cy - e, col::ORANGE);
    cv.set(cx - e, cy + e, col::ORANGE); cv.set(cx + e, cy + e, col::ORANGE);
}

void moon(Canvas& cv, int cx, int cy, int r) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            bool in  = dx * dx + dy * dy <= r * r;
            bool cut = (dx - 3) * (dx - 3) + (dy + 2) * (dy + 2) <= r * r;
            if (in && !cut) cv.set(cx + dx, cy + dy, RGB{230, 220, 160});
        }
}

void cloud(Canvas& cv, int x, int y, bool dark) {
    bitmap(cv, x, y, CLOUD, 7, dark ? col::GREY : RGB{215, 215, 225}, col::WHITE);
}

void drops(Canvas& cv, int y, uint32_t t, int n, RGB c, bool flakes) {
    for (int k = 0; k < n; k++) {
        int x  = 3 + k * (12 / n) + (k & 1);
        int dy = (int)((t / 120 + k * 2) % 6);
        if (flakes) { cv.set(x, y + dy, c); }
        else        { cv.set(x, y + dy, c); cv.set(x, y + dy + 1, c); }
    }
}

}  // namespace

void Canvas::icon(int x, int y, Icon i, uint32_t t) {
    Canvas& cv = *this;
    // Work in a 16x16 box at (x, y).
    switch (i) {
        case Icon::Sun:      sun(cv, x + 8, y + 8, 4); break;
        case Icon::Moon:     moon(cv, x + 8, y + 8, 6); break;
        case Icon::PartSun:  sun(cv, x + 10, y + 5, 3); cloud(cv, x + 0, y + 7, false); break;
        case Icon::PartMoon: moon(cv, x + 10, y + 5, 4); cloud(cv, x + 0, y + 7, false); break;
        case Icon::Cloud:    cloud(cv, x + 3, y + 2, true); cloud(cv, x + 0, y + 6, false); break;
        case Icon::Fog:
            cloud(cv, x + 1, y + 1, true);
            for (int k = 0; k < 3; k++) cv.hline(x + 1 + ((t / 400 + k) & 1), y + 10 + k * 2, 13, col::GREY);
            break;
        case Icon::Rain:     cloud(cv, x + 1, y + 1, true); drops(cv, y + 9, t, 4, col::BLUE, false); break;
        case Icon::Pour:     cloud(cv, x + 1, y + 1, true); drops(cv, y + 9, t, 6, col::BLUE, false); break;
        case Icon::Snow:     cloud(cv, x + 1, y + 1, false); drops(cv, y + 9, t / 2, 5, col::WHITE, true); break;
        case Icon::Sleet:    cloud(cv, x + 1, y + 1, true); drops(cv, y + 9, t, 3, col::BLUE, false); drops(cv, y + 10, t / 2, 2, col::WHITE, true); break;
        case Icon::Storm:
        case Icon::StormRain: {
            cloud(cv, x + 1, y + 1, true);
            if (i == Icon::StormRain) drops(cv, y + 9, t, 3, col::BLUE, false);
            if ((t / 250) % 4 != 3) {   // flicker
                const int bx = x + 8, by = y + 8;
                const int8_t bolt[][2] = {{0,0},{-1,1},{-2,2},{-1,2},{0,2},{-1,3},{-2,4},{-3,5}};
                for (auto& p : bolt) cv.set(bx + p[0], by + p[1], col::YELLOW);
            }
            break;
        }
        case Icon::Wind:
            for (int k = 0; k < 3; k++) {
                int len = 10 + (k == 1 ? 3 : 0), off = (int)((t / 150 + k * 3) % 4);
                cv.hline(x + 1 + off, y + 4 + k * 4, len - off, col::SKY);
            }
            break;
        case Icon::Alert:
            cv.fill(x + 7, y + 2, 2, 8, col::RED); cv.fill(x + 7, y + 12, 2, 2, col::RED);
            break;
        case Icon::None: break;
    }
}

Icon icon_for_condition(const char* c) {
    struct { const char* k; Icon i; } map[] = {
        {"clear-night", Icon::Moon},  {"sunny", Icon::Sun},       {"partlycloudy", Icon::PartSun},
        {"cloudy", Icon::Cloud},      {"fog", Icon::Fog},         {"rainy", Icon::Rain},
        {"pouring", Icon::Pour},      {"snowy-rainy", Icon::Sleet}, {"snowy", Icon::Snow},
        {"hail", Icon::Sleet},        {"lightning-rainy", Icon::StormRain}, {"lightning", Icon::Storm},
        {"windy-variant", Icon::Wind}, {"windy", Icon::Wind},     {"exceptional", Icon::Alert},
    };
    for (auto& m : map) if (!strcmp(c, m.k)) return m.i;
    return c[0] ? Icon::Alert : Icon::None;
}

const char* short_condition(const char* c) {
    struct { const char* k; const char* s; } map[] = {
        {"clear-night", "CLEAR"}, {"sunny", "SUNNY"},  {"partlycloudy", "PARTLY"}, {"cloudy", "CLOUDY"},
        {"fog", "FOG"},           {"rainy", "RAIN"},   {"pouring", "POURING"},     {"snowy-rainy", "SLEET"},
        {"snowy", "SNOW"},        {"hail", "HAIL"},    {"lightning-rainy", "STORM"}, {"lightning", "THUNDER"},
        {"windy-variant", "WINDY"}, {"windy", "WINDY"}, {"exceptional", "ALERT"},
    };
    for (auto& m : map) if (!strcmp(c, m.k)) return m.s;
    return c[0] ? "?" : "--";
}

const char* tiny_condition(const char* c) {
    struct { const char* k; const char* s; } map[] = {
        {"clear-night", "CLR"}, {"sunny", "SUN"},   {"partlycloudy", "PART"}, {"cloudy", "CLDY"},
        {"fog", "FOG"},         {"rainy", "RAIN"},  {"pouring", "POUR"},      {"snowy-rainy", "SLT"},
        {"snowy", "SNOW"},      {"hail", "HAIL"},   {"lightning-rainy", "STRM"}, {"lightning", "STRM"},
        {"windy-variant", "WIND"}, {"windy", "WIND"}, {"exceptional", "ALRT"},
    };
    for (auto& m : map) if (!strcmp(c, m.k)) return m.s;
    return "";
}
