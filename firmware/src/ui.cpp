#include "ui.h"
#include "settings.h"
#include "ha.h"
#include "gifs.h"

#include <Arduino.h>
#include <time.h>
#include <string.h>
#include <stdio.h>

namespace ui {
namespace {

using namespace settings;

Canvas cv, prev, out;
Boot boot = Boot::Starting;
char boot_info[48] = "";
uint8_t screen = S_CLOCK;
uint32_t screen_since = 0, wipe_start = 0, boot_since = 0;
bool wiping = false;
uint32_t hold_until = 0;        // play_gif(): no rotation until then
char pending_gif[28] = "";
bool test_on = false;
RGB test_col{};
uint8_t test_bright = 0;
uint32_t test_until = 0;

const RGB B = col::WHITE;      // "bright" phosphor
const RGB D = col::DIM;        // "dim" phosphor

bool time_ok() { return time(nullptr) > 1700000000; }

bool now_tm(struct tm& t) {
    time_t s = time(nullptr);
    localtime_r(&s, &t);
    return time_ok();
}

// ── screens ──────────────────────────────────────────────────────────────────

void draw_clock(uint32_t ms) {
    const auto& c = get();
    struct tm t;
    if (!now_tm(t)) {                       // no NTP yet: blinking --:--
        cv.text_center(2, "TIME", D);
        if ((ms / 500) & 1) cv.text_center(14, "--:--", B);
        return;
    }
    static const char* DOW[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    static const char* MON[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    char date[16];
    snprintf(date, sizeof(date), "%s %d %s", DOW[t.tm_wday], t.tm_mday, MON[t.tm_mon]);   // "SU 1 NOV", fits 32 px
    cv.text_center(1, date, D);

    int h = t.tm_hour;
    if (!c.h24) { h %= 12; if (!h) h = 12; }
    char hh[3], mm[3];
    snprintf(hh, sizeof(hh), c.h24 ? "%02d" : "%2d", h);
    snprintf(mm, sizeof(mm), "%02d", t.tm_min);
    const int y = 9;
    if (hh[0] != ' ') cv.big_digit(1, y, hh[0], B);
    cv.big_digit(8, y, hh[1], B);
    if (t.tm_sec & 1 || true) {             // colon: solid, the seconds bar ticks instead
        RGB cc = (ms % 1000) < 500 ? B : D;
        cv.fill(15, y + 2, 2, 2, cc);
        cv.fill(15, y + 6, 2, 2, cc);
    }
    cv.big_digit(18, y, mm[0], B);
    cv.big_digit(25, y, mm[1], B);

    // bottom line: outside temp + condition
    const auto& w = ha::weather();
    const auto& tv = ha::temp();
    char bot[16] = "";
    if (tv.ok && tv.numeric)  snprintf(bot, sizeof(bot), "%d*", (int)lroundf(tv.num));
    else if (w.ok)            snprintf(bot, sizeof(bot), "%d*", (int)lroundf(w.temp));
    if (bot[0]) cv.text(1, 23, bot, B);
    if (w.ok) {
        const char* s = tiny_condition(w.condition);
        cv.text(cv.W - Canvas::text_width(s) - 1, 23, s, D);
    }
    if (c.secbar) {                         // tape-counter style seconds bar
        int n = (t.tm_sec * 30) / 59;
        cv.hline(1, 30, 30, col::FAINT);
        cv.hline(1, 30, n + 1, D);
    }
}

void big_number(int value, int y, RGB c) {
    char s[6];
    snprintf(s, sizeof(s), "%d", value);
    int n = strlen(s);
    int w = n * 7 - 1 + 4;                  // digits + degree mark
    int x = (Canvas::W - w) / 2;
    for (int i = 0; i < n; i++) {
        if (s[i] == '-') cv.fill(x, y + 4, 5, 2, c), x += 7;
        else             cv.big_digit(x, y, s[i], c), x += 7;
    }
    cv.fill(x, y, 3, 3, c);                 // degree
    cv.set(x + 1, y + 1, col::BLACK);
}

void draw_temp(uint32_t) {
    const auto& tv = ha::temp();
    const auto& w = ha::weather();
    cv.text_center(1, "OUTSIDE", D);
    float v; bool ok = false;
    if (tv.ok && tv.numeric) { v = tv.num; ok = true; }
    else if (w.ok)           { v = w.temp; ok = true; }
    if (!ok) { cv.text_center(14, "--", B); return; }
    big_number((int)lroundf(v), 10, B);
    char line[16];
    if (w.ok && w.humidity >= 0) snprintf(line, sizeof(line), "H %d%%", w.humidity);
    else                         snprintf(line, sizeof(line), "%.1f*", v);
    cv.text_center(25, line, D);
}

void draw_weather(uint32_t ms) {
    const auto& w = ha::weather();
    if (!w.ok) {
        cv.text_center(5, "WEATHER", D);
        cv.text_center(16, ha::status() == ha::Status::Ok ? "--" : "NO HA", B);
        return;
    }
    cv.icon(8, 0, icon_for_condition(w.condition), ms);
    char s[16];
    snprintf(s, sizeof(s), "%d*%s", (int)lroundf(w.temp), w.unit);
    cv.text_center(19, s, col::WHITE);
    cv.text_center(26, short_condition(w.condition), D);
}

void draw_sensors(uint32_t) {
    int y = 1;
    for (int i = 0; i < EXTRA; i++) {
        if (!get().extra[i].entity[0]) continue;
        const auto& v = ha::extra(i);
        char lab[5];
        strlcpy(lab, get().extra[i].label[0] ? get().extra[i].label : v.name, sizeof(lab));
        // "20*C" -> "20*": the degree mark is enough, and it leaves room for a 4-letter label.
        char val[12];
        strlcpy(val, v.text, sizeof(val));
        size_t n = strlen(val);
        if (n >= 2 && val[n - 2] == '*' && (val[n - 1] == 'C' || val[n - 1] == 'F')) val[n - 1] = 0;
        int vx = cv.W - Canvas::text_width(val);
        cv.text(1, y, lab, D);
        cv.text(vx < 18 ? 18 : vx, y, val, B);
        y += 8;
    }
    if (y == 1) cv.text_center(14, "NO DATA", D);
}

void draw_boot(uint32_t ms) {
    cv.text(1, 1, "PIXOO", B);
    cv.text(1, 8, "READY.", D);
    if ((ms / 400) & 1) cv.fill(1, 15, 3, 5, B);           // blinking block cursor
    const char* msg = boot == Boot::Setup ? "SETUP" : boot == Boot::Connecting ? "WIFI" : "";
    if (msg[0]) cv.text(6, 15, msg, B);
    if (boot == Boot::Connecting) for (int i = 0; i < 3; i++) if ((ms / 300) % 4 > (uint32_t)i) cv.set(24 + i * 2, 19, B);
    if (boot_info[0]) {                                     // scrolling ticker
        int w = Canvas::text_width(boot_info) + 12;
        int x = Canvas::W - (int)((ms / 70) % (uint32_t)(w + Canvas::W));
        cv.text(x, 25, boot_info, D);
    }
}

// ── theme ────────────────────────────────────────────────────────────────────

void draw_gif(uint32_t ms) {
    if (!gifs::any()) {
        cv.text_center(6, "NO GIFS", D);
        cv.text_center(16, "UPLOAD", B);
        cv.text_center(23, "ON WEB", D);
        return;
    }
    gifs::render(cv, ms);
}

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
                const RGB& t = tint[cfg.theme];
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
        case S_TEMP:    draw_temp(ms); break;
        case S_WEATHER: draw_weather(ms); break;
        case S_SENSORS: draw_sensors(ms); break;
        case S_GIF:     draw_gif(ms); break;
    }
}

uint8_t next_enabled(uint8_t from) {
    for (uint8_t k = 1; k <= S_COUNT; k++) {
        uint8_t s = (from + k) % S_COUNT;
        if (get().screens & (1 << s)) return s;
    }
    return S_CLOCK;
}

}  // namespace

void set_boot(Boot b, const char* info) {
    if (b == Boot::Online && boot != Boot::Online) { screen_since = millis(); screen = S_CLOCK; }
    boot = b;
    strlcpy(boot_info, info ? info : "", sizeof(boot_info));
}

void show(uint8_t s) {
    if (s >= S_COUNT) return;
    prev = out;
    if (screen == S_GIF && s != S_GIF) gifs::stop();
    if (s == S_GIF) { gifs::start(pending_gif); pending_gif[0] = 0; }   // next GIF (or the requested one)
    screen = s;
    screen_since = millis();
    wipe_start = millis();
    wiping = true;
}

uint8_t current() { return screen; }

const Canvas& render(uint32_t ms) {
    if (test_on && (int32_t)(ms - test_until) >= 0) test_on = false;
    if (test_on) { out.clear(test_col); return out; }
    bool held = hold_until && (int32_t)(ms - hold_until) < 0;
    if (hold_until && !held) { hold_until = 0; screen_since = 0; }      // requested GIF done: rotate on
    uint32_t dwell = (screen == S_GIF ? get().gif_s : get().dwell_s) * 1000UL;
    if (boot == Boot::Online && !held && ms - screen_since >= dwell) {
        uint8_t n = next_enabled(screen);
        if (n != screen) show(n);
        else if (screen == S_GIF) show(S_GIF);                         // GIFS only: next GIF
        else screen_since = ms;
    }
    if (!held && !(get().screens & (1 << screen)) && boot == Boot::Online) show(next_enabled(screen));

    draw(screen, ms);
    out = cv;
    apply_theme(out, !(screen == S_GIF && !get().gif_tint));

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

void play_gif(const char* name, uint32_t for_ms) {
    strlcpy(pending_gif, name ? name : "", sizeof(pending_gif));
    show(S_GIF);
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
