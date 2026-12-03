#include "ui.h"
#include "settings.h"
#include "ha.h"
#include "gifs.h"
#include "icons.h"
#include "games.h"
#include "stream.h"

#include <Arduino.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

namespace ui {
namespace {

using namespace settings;

// All canvases are static: core 0 has an 8 KB stack and one canvas is 3 KB.
Canvas cv, prev, out;
Boot boot = Boot::Starting;
char boot_info[48] = "";
uint8_t screen = S_CLOCK;
uint32_t screen_since = 0, wipe_start = 0, gif_since = 0;
bool wiping = false;
uint32_t hold_until = 0;        // show_manual() / play_gif(): no rotation until then
bool gif_locked = false;        // play_gif(): stay on that one GIF
char pending_gif[28] = "";
bool test_on = false;
bool have_gifs = false;
uint32_t gifs_checked = 0;

struct Notice {
    const IconDef* icon = nullptr;
    ha::Event kind = ha::Event::None;
    const char* text = "";
    RGB accent{};
    uint32_t start = 0, until = 0;
} notice;
bool notice_on = false;
RGB test_col{};
uint8_t test_bright = 0;
uint32_t test_until = 0;

const RGB B = col::WHITE;      // "bright" phosphor
const RGB D = col::DIM;        // "dim" phosphor
const RGB F = col::FAINT;

bool time_ok() { return time(nullptr) > 1700000000; }

bool now_tm(struct tm& t) {
    time_t s = time(nullptr);
    localtime_r(&s, &t);
    return time_ok();
}

// Milliseconds into the current second (time() only has whole seconds).
uint32_t sub_second(uint32_t ms) {
    static time_t last = 0;
    static uint32_t at = 0;
    time_t s = time(nullptr);
    if (s != last) { last = s; at = ms; }
    uint32_t d = ms - at;
    return d > 999 ? 999 : d;
}

// 0..256 progress of an animation that started at `start` and lasts `len` ms,
// eased (smoothstep). Before the start: 0.
int ease(uint32_t ms, uint32_t start, uint32_t len) {
    int32_t d = (int32_t)(ms - start);
    if (d <= 0) return 0;
    if ((uint32_t)d >= len) return 256;
    uint32_t t = (uint32_t)d * 256 / len;
    return (int)(t * t * (768 - 2 * t) >> 16);
}

// A block digit rolling like an odometer: `from` leaves upwards, `to` comes
// up from below (k = 0..256).
void roll_digit(int x, int y, char from, char to, int k, RGB c) {
    if (k >= 256 || from == to) { cv.big_digit(x, y, to, c); return; }
    int off = 12 * k >> 8;
    cv.clip(x, y, Canvas::BIG_W, Canvas::BIG_H);
    cv.big_digit(x, y - off, from, c);
    cv.big_digit(x, y + 12 - off, to, c);
    cv.noclip();
}

// ── CLOCK: time, date, weather ───────────────────────────────────────────────

struct Roll { char from = ' ', to = ' '; uint32_t at = 0; };
Roll clock_d[4];
bool clock_init = false;

void info_line(int x, int y, const char* const* items, int n, uint32_t ms) {
    if (n <= 0) return;
    const uint32_t EACH = 4000, MOVE = 350;
    uint32_t k = ms / EACH, age = ms % EACH;
    const char* cur = items[k % n];
    if (n == 1 || age >= MOVE) { cv.text(x, y, cur, D); return; }
    int off = 6 * ease(age, 0, MOVE) >> 8;
    cv.clip(0, y, Canvas::W, 5);
    cv.text(x, y - off, items[(k + n - 1) % n], D);
    cv.text(x, y + 6 - off, cur, D);
    cv.noclip();
}

void draw_clock(uint32_t ms) {
    const auto& c = get();
    struct tm t;
    if (!now_tm(t)) {                       // no NTP yet: blinking --:--
        cv.text_center(2, "TIME", D);
        if ((ms / 500) & 1) cv.text_center(14, "--:--", B);
        return;
    }
    uint32_t sub = sub_second(ms);
    static const char* DOW[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    static const char* MON[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    // "WE 11 NOV" in parts with 3 px gaps: a ' ' gap is 4 px, which makes two-digit days 33 px (> 32).
    char day[4];
    snprintf(day, sizeof(day), "%d", t.tm_mday);
    const char* parts[3] = {DOW[t.tm_wday], day, MON[t.tm_mon]};
    const int GAP = 3;
    int dw = 2 * GAP;
    for (auto p : parts) dw += Canvas::text_width(p);
    int dx = (Canvas::W - dw) / 2;
    for (auto p : parts) { cv.text(dx, 1, p, D); dx += Canvas::text_width(p) + GAP; }

    // HH:MM, each digit rolls when it changes (right to left, like a counter).
    int h = t.tm_hour;
    if (!c.h24) { h %= 12; if (!h) h = 12; }
    char d[5];
    snprintf(d, sizeof(d), c.h24 ? "%02d%02d" : "%2d%02d", h, t.tm_min);
    static const int X[4] = {1, 8, 18, 25};
    const int y = 8;
    for (int i = 0; i < 4; i++) {
        Roll& r = clock_d[i];
        if (!clock_init) { r.from = r.to = d[i]; r.at = 0; }
        else if (r.to != d[i]) { r.from = r.to; r.to = d[i]; r.at = ms + (3 - i) * 90; }
        roll_digit(X[i], y, r.from, r.to, ease(ms, r.at, 450), B);
    }
    clock_init = true;
    // colon: breathes once a second instead of blinking
    int k = (int)(128 + 127 * cosf(sub * (2 * (float)M_PI / 1000)));
    RGB cc = mix(D, B, k);
    cv.fill(15, y + 2, 2, 2, cc);
    cv.fill(15, y + 6, 2, 2, cc);

    // seconds: a comet sweeping along a faint track, sub-pixel smooth
    if (c.secbar) {
        int p = (int)((t.tm_sec * 1000 + sub) * 30 * 16 / 60000);    // 1/16 px
        for (int x = 0; x < 30; x++) {
            int dist = p - x * 16;                                    // how far the head is past this pixel
            RGB px = F;
            if (dist >= 0 && dist < 16) px = mix(F, B, dist * 16);    // head, fading in
            else if (dist >= 16 && dist < 16 * 5) px = mix(B, D, (dist - 16) * 4);   // tail
            else if (dist >= 16 * 5) px = D;
            cv.set(1 + x, 19, px);
        }
    }

    // weather: icon, outside temperature, then condition / humidity taking turns
    const auto& w = ha::weather();
    const auto& tv = ha::temp();
    char temp[12] = "";
    if (tv.ok && tv.numeric)  snprintf(temp, sizeof(temp), "%ld*%s", lroundf(tv.num), w.ok ? w.unit : "C");
    else if (w.ok)            snprintf(temp, sizeof(temp), "%ld*%s", lroundf(w.temp), w.unit);
    const IconDef* mi = w.ok ? icons::mini(w.condition) : nullptr;
    int tx = mi ? 12 : 1;
    if (mi) icons::draw(cv, mi, 2, 22, ms);
    if (!temp[0] && !w.ok) {
        cv.text(tx, 24, ha::status() == ha::Status::Ok || ha::status() == ha::Status::Connecting ? "--" : "NO HA", D);
        return;
    }
    if (temp[0]) cv.text(tx, 21, temp, B);
    static char hum[8];
    const char* items[2];
    int n = 0;
    if (w.ok && tiny_condition(w.condition)[0]) items[n++] = tiny_condition(w.condition);
    const auto& hv = ha::humidity();
    if (hv.ok && hv.numeric) { snprintf(hum, sizeof(hum), "H%ld%%", lroundf(hv.num)); items[n++] = hum; }
    info_line(tx, 27, items, n, ms);
}

// ── CLIMATE: one page per place, temperature + humidity ─────────────────────

struct Page { const char* label; const ha::Value* t; const ha::Value* h; bool outside; };
Page pages[1 + ROOMS];

const ha::Value& outside_temp() {
    static ha::Value v;
    const auto& tv = ha::temp();
    if (tv.ok && tv.numeric) return tv;
    const auto& w = ha::weather();
    v = ha::Value{};
    if (w.ok) { v.ok = v.numeric = true; v.num = w.temp; }
    return v;
}

int collect_pages() {
    const auto& c = get();
    int n = 0;
    if (c.ent_temp[0] || c.ent_weather[0])
        pages[n++] = {"OUT", &outside_temp(), (c.ent_hum[0] || c.ent_weather[0]) ? &ha::humidity() : nullptr, true};
    for (int i = 0; i < ROOMS; i++) {
        if (!c.room[i].temp[0]) continue;
        pages[n++] = {c.room[i].label[0] ? c.room[i].label : "ROOM", &ha::room_temp(i),
                      c.room[i].hum[0] ? &ha::room_hum(i) : nullptr, false};
    }
    return n;
}

// MDI-style glyphs, drawn so they can fill up: '#' outline, 'i' inside.
const char* const THERMO[12] = {".###.", ".#i#.", ".#i#.", ".#i#.", ".#i#.", ".#i#.", ".#i#.", ".#i#.",
                                "##i##", "#iii#", "#iii#", ".###."};
const char* const DROP[10] = {"...#...", "..#i#..", "..#i#..", ".#iii#.", ".#iii#.", "#iiiii#", "#iiiii#",
                              "#iiiii#", ".#iii#.", "..###.."};
const char* const HOUSE[5] = {"..#..", ".###.", "#####", ".#.#.", ".###."};
const char* const TREE[5]  = {".###.", "#####", "#####", ".###.", "..#.."};

void glyph5(int x, int y, const char* const* rows, RGB c) {
    for (int j = 0; j < 5; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] == '#') cv.set(x + i, y + j, c);
}

// Thermometer: the mercury rises to the temperature when the page appears.
void thermometer(int x, int y, float temp, bool outside, uint32_t age) {
    const RGB edge{205, 210, 220}, merc{255, 64, 64};
    float lo = outside ? -10 : 10, hi = outside ? 35 : 30;
    float f = (temp - lo) / (hi - lo);
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    int level = (int)lroundf(f * 7 * ease(age, 100, 900) / 256);       // tube pixels filled (rows 7..1)
    int glow = 200 + (int)(56 * sinf(age / 450.0f));                   // the bulb glows softly
    for (int j = 0; j < 12; j++)
        for (int i = 0; i < 5; i++) {
            char ch = THERMO[j][i];
            if (ch == '#') cv.set(x + i, y + j, edge);
            else if (ch == 'i') {
                bool tube = j <= 7;
                if (!tube) cv.set(x + i, y + j, scale(merc, glow));
                else if (j >= 8 - level) cv.set(x + i, y + j, merc);
            }
        }
}

// Water drop that fills to the humidity, with a little wave on the surface.
void drop(int x, int y, float hum, uint32_t age) {
    const RGB edge{175, 212, 255}, water{50, 140, 255}, crest{90, 220, 255};
    float f = hum / 100;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    int rows = (int)lroundf(f * 8 * ease(age, 100, 900) / 256);        // inside rows 1..8
    int top = 9 - rows;
    for (int j = 0; j < 10; j++)
        for (int i = 0; i < 7; i++) {
            char ch = DROP[j][i];
            if (ch == '#') cv.set(x + i, y + j, edge);
            else if (ch == 'i' && j >= top) {
                bool surface = j == top && rows > 0 && ((i + age / 220) % 3 == 0);
                cv.set(x + i, y + j, surface ? crest : water);
            }
        }
}

// A reading in block digits that roll in one after another. Temperatures get
// a degree mark and one small decimal when there's room; humidity a '%'.
void big_reading(int x, int y, const ha::Value* v, bool pct, uint32_t age) {
    if (!v || !v->ok || !v->numeric) { cv.text(x, y + 3, v && v->ok ? v->text : "--", D); return; }
    long n = lroundf(pct ? v->num : v->num * 10);
    bool neg = n < 0;
    if (neg) n = -n;
    long ip = pct ? n : n / 10;
    int dec = pct ? -1 : (int)(n % 10);
    char s[8];
    snprintf(s, sizeof(s), "%ld", ip);
    int len = strlen(s);
    if (pct && len * 7 + 3 > Canvas::W - x) x = Canvas::W - (len * 7 + 3);   // "100%"
    if (neg) { cv.fill(x, y + 4, 3, 2, B); x += 4; }
    for (int i = 0; i < len; i++, x += 7)
        roll_digit(x, y, ' ', s[i], ease(age, 150 + i * 110, 400), B);
    if (pct) { cv.text(x, y + 5, "%", D); return; }
    cv.fill(x, y, 3, 3, D);                                             // degree mark
    cv.set(x + 1, y + 1, col::BLACK);
    if (dec >= 0 && x + 3 < Canvas::W) {
        char ds[3] = {'.', (char)('0' + dec), 0};
        cv.text(x - 1, y + 5, ds, D);
    }
}

void draw_page(const Page& p, int ox, uint32_t age) {
    glyph5(ox + 1, 1, p.outside ? TREE : HOUSE, p.outside ? RGB{70, 215, 110} : RGB{255, 200, 90});
    char lab[5];
    strlcpy(lab, p.label, sizeof(lab));
    cv.text(ox + 8, 1, lab, B);
    int ty = p.h ? 7 : 13;                                              // no humidity: centre the temperature
    float t = p.t->ok && p.t->numeric ? p.t->num : (p.outside ? -10 : 10);
    thermometer(ox + 2, ty, t, p.outside, age);
    big_reading(ox + 9, ty + 1, p.t, false, age);
    if (p.h) {
        drop(ox + 1, 21, p.h->ok && p.h->numeric ? p.h->num : 0, age);
        big_reading(ox + 9, 21, p.h, true, age + 120);
    }
}

void draw_climate(uint32_t ms) {
    int n = collect_pages();
    if (!n) {
        cv.text_center(6, "CLIMATE", D);
        cv.text_center(16, "SET UP", B);
        cv.text_center(23, "ROOMS", D);
        return;
    }
    // Pages share the screen's time, at least 4 s each.
    uint32_t page_ms = get().scr_s[S_CLIMATE] * 1000UL / n;
    if (page_ms < 4000) page_ms = 4000;
    uint32_t el = ms - screen_since;
    int p = (el / page_ms) % n;
    uint32_t age = el % page_ms;
    const uint32_t SLIDE = 450;
    if (el >= page_ms && age < SLIDE && n > 1) {                       // slide the previous page out to the left
        int off = Canvas::W * ease(age, 0, SLIDE) >> 8;
        draw_page(pages[(p + n - 1) % n], -off, page_ms);
        draw_page(pages[p], Canvas::W - off, age);
    } else {
        draw_page(pages[p], 0, age);
    }
    for (int i = 0; i < n && n > 1; i++)                                // page dots along the bottom edge
        cv.set(Canvas::W / 2 - n + 1 + i * 2, Canvas::H - 1, i == p ? B : F);
}

// ── GIFS ─────────────────────────────────────────────────────────────────────

void draw_gif(uint32_t ms) {
    if (!have_gifs) {
        cv.text_center(6, "NO GIFS", D);
        cv.text_center(16, "UPLOAD", B);
        cv.text_center(23, "ON WEB", D);
        return;
    }
    gifs::render(cv, ms);
}

// ── boot / setup / safe mode ─────────────────────────────────────────────────

void draw_boot(uint32_t ms) {
    cv.text(1, 1, "PIXOO", B);
    cv.text(1, 8, boot == Boot::Safe ? "SAFE" : "READY.", boot == Boot::Safe ? col::RED : D);
    if ((ms / 400) & 1) cv.fill(1, 15, 3, 5, B);           // blinking block cursor
    const char* msg = boot == Boot::Setup ? "SETUP" : boot == Boot::Connecting ? "WIFI" : boot == Boot::Safe ? "MODE" : "";
    if (msg[0]) cv.text(6, 15, msg, B);
    if (boot == Boot::Connecting) for (int i = 0; i < 3; i++) if ((ms / 300) % 4 > (uint32_t)i) cv.set(24 + i * 2, 19, B);
    if (boot_info[0]) {                                     // scrolling ticker
        int w = Canvas::text_width(boot_info) + 12;
        int x = Canvas::W - (int)((ms / 70) % (uint32_t)(w + Canvas::W));
        cv.text(x, 25, boot_info, D);
    }
}

// ── notifications ────────────────────────────────────────────────────────────

void draw_notice(uint32_t ms) {
    uint32_t age = ms - notice.start;
    cv.clear();
    int pulse = 192 + (int)(64 * sinf(age / 300.0f));
    RGB edge = scale(notice.accent, pulse);
    for (int i = 0; i < Canvas::W; i++) { cv.set(i, 0, edge); cv.set(i, Canvas::H - 1, edge); cv.set(0, i, edge); cv.set(Canvas::W - 1, i, edge); }
    int dx = 0;
    if (notice.kind == ha::Event::Doorbell) {               // ring hard, then now and then
        bool burst = age < 1500 || (age % 2500) < 600;
        if (burst) dx = ((age / 70) % 2) ? 1 : -1;
    }
    icons::draw(cv, notice.icon, 8 + dx, 3, age);
    cv.text_center(23, notice.text, col::WHITE);
}

// ── theme, rotation ──────────────────────────────────────────────────────────

void apply_theme(Canvas& c, bool tint_on) {
    const auto& cfg = get();
    static const RGB tint[] = {{61, 255, 114}, {255, 179, 26}, {230, 238, 255}};
    for (int y = 0; y < Canvas::H; y++) {
        uint16_t scan = (cfg.scanlines && (y & 1)) ? 150 : 256;   // LED "scanlines": odd rows dimmer
        for (int x = 0; x < Canvas::W; x++) {
            uint8_t* p = c.px + (y * Canvas::W + x) * 3;
            uint16_t r = p[0], g = p[1], b = p[2];
            if (tint_on && cfg.theme != COLOR) {
                uint16_t l = (r * 77 + g * 150 + b * 29) >> 8;   // luminance
                const RGB t = cfg.theme == CUSTOM ? RGB{cfg.color[0], cfg.color[1], cfg.color[2]} : tint[cfg.theme];
                r = t.r * l / 255; g = t.g * l / 255; b = t.b * l / 255;
            }
            p[0] = r * scan >> 8; p[1] = g * scan >> 8; p[2] = b * scan >> 8;
        }
    }
}

void draw(uint8_t s, uint32_t ms) {
    cv.clear();
    if (boot != Boot::Online) { draw_boot(ms); return; }
    switch (s) {
        case S_CLOCK:   draw_clock(ms); break;
        case S_CLIMATE: draw_climate(ms); break;
        case S_GIF:     draw_gif(ms); break;
        case S_SNAKE: case S_BLOCKS: case S_SHOOTER: case S_MAZE: games::draw((games::Id)(s - S_SNAKE), cv, ms); break;
    }
}

bool usable(uint8_t s) {
    if (!get().scr_on[s]) return false;
    if (s == S_GIF) return have_gifs;
    if (s == S_CLIMATE) return collect_pages() > 0;
    return true;
}

uint8_t next_enabled(uint8_t from) {
    for (uint8_t k = 1; k <= S_COUNT; k++) {
        uint8_t s = (from + k) % S_COUNT;
        if (usable(s)) return s;
    }
    return S_CLOCK;
}

void start_wipe(uint32_t ms) {
    prev = out;
    wipe_start = ms;
    wiping = true;
}

}  // namespace

void set_boot(Boot b, const char* info) {
    if (b == Boot::Online && boot != Boot::Online) { screen_since = millis(); screen = S_CLOCK; }
    boot = b;
    strlcpy(boot_info, info ? info : "", sizeof(boot_info));
}

void show(uint8_t s) {
    if (s >= S_COUNT) return;
    uint32_t now = millis();
    if (screen == S_GIF && s != S_GIF) gifs::stop();
    if (s == S_GIF) { gifs::start(pending_gif); pending_gif[0] = 0; gif_since = now; }   // next GIF (or the requested one)
    gif_locked = false;
    hold_until = 0;
    screen = s;
    screen_since = now;
    start_wipe(now);
}

uint8_t current() { return screen; }

const Canvas& render(uint32_t ms) {
    if (test_on && (int32_t)(ms - test_until) >= 0) test_on = false;
    if (test_on) { out.clear(test_col); return out; }
    if (ms - gifs_checked > 2000 || !gifs_checked) { gifs_checked = ms | 1; have_gifs = gifs::any(); }
    if (notice_on && (int32_t)(ms - notice.until) >= 0) {       // notification over: back to the screen
        notice_on = false;
        start_wipe(ms);
    }
    if (notice_on) {
        draw_notice(ms);
        out = cv;
        apply_theme(out, false);                                // full colour: it should grab attention
        return out;
    }
    static bool streaming = false;                              // a computer is streaming frames
    if (stream::active(ms)) {
        streaming = true;
        memcpy(out.px, stream::frame(), sizeof(out.px));
        apply_theme(out, false);                                // its own colours (scanlines still apply)
        return out;
    }
    if (streaming) { streaming = false; start_wipe(ms); screen_since = ms; }
    int hg = games::human_game();                                   // someone is playing: stay on that game
    if (boot == Boot::Online && hg >= 0 && screen != S_SNAKE + hg) show(S_SNAKE + hg);
    bool held = (hold_until && (int32_t)(ms - hold_until) < 0) || (hg >= 0 && screen == S_SNAKE + hg);
    if (hold_until && !held) { hold_until = 0; gif_locked = false; screen_since = 0; }   // manual pick over: rotate on
    if (boot == Boot::Online && !held) {
        if (!usable(screen)) {
            uint8_t n = next_enabled(screen);
            if (n != screen) show(n);
        } else if (ms - screen_since >= get().scr_s[screen] * 1000UL) {
            uint8_t n = next_enabled(screen);
            if (n != screen) show(n);
            else screen_since = ms;                             // the only screen: stay
        }
    }
    // GIFS: the next GIF every gif_s seconds while the screen is up.
    if (boot == Boot::Online && screen == S_GIF && have_gifs && !gif_locked && ms - gif_since >= get().gif_s * 1000UL) {
        gifs::start("");
        gif_since = ms;
        start_wipe(ms);
    }

    draw(screen, ms);
    out = cv;
    // GIFs keep their colours, unless "tint GIFs" is on with a phosphor theme.
    apply_theme(out, !(screen == S_GIF && (!get().gif_tint || get().theme == CUSTOM)));

    if (wiping) {                       // CRT-style wipe: a bright line sweeps down over the old picture
        int row = (int)((ms - wipe_start) / 12);
        if (row >= Canvas::H) wiping = false;
        else {
            for (int y = row + 1; y < Canvas::H; y++)
                memcpy(out.px + y * Canvas::W * 3, prev.px + y * Canvas::W * 3, Canvas::W * 3);
            for (int x = 0; x < Canvas::W; x++) {
                uint8_t* p = out.px + (row * Canvas::W + x) * 3;
                p[0] = p[0] / 2 + 100; p[1] = p[1] / 2 + 100; p[2] = p[2] / 2 + 100;
            }
        }
    }
    return out;
}

const Canvas& last() { return out; }

void notify(ha::Event e) {
    const auto& c = get();
    const char* icon; RGB acc; uint32_t s;
    switch (e) {
        case ha::Event::Doorbell:   icon = "doorbell";    notice.text = "VISITOR"; acc = {255, 200, 40}; s = c.bell_s; break;
        case ha::Event::DoorOpen:   icon = "door-open";   notice.text = "OPEN";    acc = {255, 140, 30}; s = c.door_s; break;
        case ha::Event::DoorClosed: icon = "door-closed"; notice.text = "CLOSED";  acc = {70, 215, 110}; s = c.door_s; break;
        default: return;
    }
    notice.icon = icons::find(icon);
    notice.kind = e;
    notice.accent = acc;
    notice.start = millis();
    notice.until = notice.start + s * 1000UL;
    notice_on = true;
}

void notify_clear() { if (notice_on) notice.until = millis(); }
bool notice_active() { return notice_on; }

void show_manual(uint8_t s) {
    if (s >= S_COUNT) return;
    show(s);
    hold_until = millis() + get().scr_s[s] * 1000UL;
}

void play_gif(const char* name, uint32_t for_ms) {
    strlcpy(pending_gif, name ? name : "", sizeof(pending_gif));
    show(S_GIF);
    gif_locked = true;
    hold_until = millis() + (for_ms ? for_ms : 1);
}

void set_test(RGB c, uint8_t b, uint32_t for_ms) {
    test_col = c; test_bright = b; test_until = millis() + for_ms; test_on = true;
}
void clear_test() { test_on = false; }
bool test_active(uint8_t* b) {
    if (test_on && (int32_t)(millis() - test_until) >= 0) test_on = false;
    if (test_on && b) *b = test_bright;
    return test_on;
}

}  // namespace ui
