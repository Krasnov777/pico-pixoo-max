// Host preview: the real settings/ui/gfx/icons code on a computer, with fake
// HA readings, GIFs and clock. Renders ~135 s of the rotation (clock, climate,
// a doorbell at 128 s) into frames.bin (one 32x32 RGB frame per 40 ms) and
// checks it with AddressSanitizer: test screen changes before an OTA update.
//   tools/host/build.sh && tools/host/preview [theme 0-4] [#rrggbb]
//   python3 tools/host/sheet.py frames.bin out.png 5000,64000,98500,129000 4
#include "Arduino.h"
#include "LittleFS.h"
#include "settings.h"
#include "ha.h"
#include "gifs.h"
#include "ui.h"
#include <time.h>
#include <sys/time.h>
uint32_t fake_ms = 1000;
SerialStub Serial;
FS LittleFS;
time_t fake_time = 0;
// time(): override via a global used by ui (we patch time with a macro below)
extern "C" time_t time(time_t* t) { if (t) *t = fake_time; return fake_time; }

namespace ha {
Value t, h, rt[4], rh[4]; Weather w; Event ev = Event::None;
void begin() {} void reconfigure() {} void tick() {} int test() { return 200; }
Event take_event() { Event e = ev; ev = Event::None; return e; }
const Value& temp() { return t; } const Value& humidity() { return h; } const Weather& weather() { return w; }
const Value& room_temp(int i) { return rt[i]; } const Value& room_hum(int i) { return rh[i]; }
Status status() { return Status::Ok; } const char* status_text() { return "ok"; } uint16_t last_ms() { return 0; }
}
namespace gifs {
bool start(const char*) { return true; } void stop() {} bool any() { return false; }
void render(Canvas& c, uint32_t) { c.text(1, 1, "GIF", col::WHITE); } const char* current() { return ""; }
}
static void val(ha::Value& v, float x, const char* txt) { v.ok = v.numeric = true; v.num = x; snprintf(v.text, sizeof v.text, "%s", txt); }

int main(int argc, char** argv) {
    // a 0.3.x config, to test the migration
    const char* old = R"({"ha":{"url":"http://x:8123","token":"t","temp":"sensor.outside_temperature","weather":"weather.home","poll_s":60,
      "extra":[{"entity":"sensor.upstairs_temperature","label":"UP"},{"entity":"sensor.downstairs_temperature","label":"DOWN"},
      {"entity":"sensor.living_room_temperature","label":"LIV"},{"entity":"sensor.bedroom_temperature","label":"BED"}]},
      "display":{"bright":30,"theme":0,"scanlines":true,"screens":27,"dwell_s":10,"secbar":true,"night_from":23,"night_to":6,"night_bright":0,"gif_s":15,"gif_tint":false},
      "time":{"tz":"CET-1CEST,M3.5.0,M10.5.0/3","ntp":"pool.ntp.org","h24":true}})";
    settings::begin();
    JsonDocument d; deserializeJson(d, old);
    settings::apply(d.as<JsonVariantConst>());
    JsonDocument p; deserializeJson(p, R"({"ha":{"rooms":[{},{},{"hum":"sensor.living_room_humidity"},{"hum":"sensor.bedroom_humidity"}]},
        "notify":{"bell":"binary_sensor.doorbell_visitor","door":"binary_sensor.front_door"}})");
    settings::apply(p.as<JsonVariantConst>());
    JsonDocument o; settings::to_json(o, false);
    { std::string js; serializeJson(o, js); puts(js.c_str()); }

    int theme = argc > 1 ? atoi(argv[1]) : 3;
    JsonDocument th; th["display"]["theme"] = theme; th["display"]["color"] = argc > 2 ? argv[2] : "#ff3c8c"; settings::apply(th.as<JsonVariantConst>());

    val(ha::t, 8.4f, "8.4*C"); val(ha::h, 90, "90%");
    ha::w.ok = true; strcpy(ha::w.condition, "rainy"); ha::w.temp = 8; ha::w.humidity = 90;
    val(ha::rt[0], 19.5f, "19.5*C"); val(ha::rt[1], 18.8f, "18.8*C"); val(ha::rt[2], 18.1f, "18.1*C"); val(ha::rt[3], -12.3f, "-12*C");
    val(ha::rh[2], 44, "44%"); val(ha::rh[3], 100, "100%");

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
    fake_time = 1793872737;   // 2026-11-05 ~09:58:57 CET
    ui::set_boot(ui::Boot::Online, "x");
    FILE* f = fopen("frames.bin", "wb");
    // 0..70 s: clock (with a minute rollover); then climate 60 s; frames every 40 ms, dumped every 2nd
    uint32_t start_ms = fake_ms;
    for (uint32_t t = 0; t < 135000; t += 20) {
        fake_ms = start_ms + t;
        fake_time = 1793872737 + (t + 300) / 1000;
        if (t == 128000) ha::ev = ha::Event::Doorbell;
        ha::Event e = ha::take_event(); if (e != ha::Event::None) ui::notify(e);
        const Canvas& c = ui::render(fake_ms);
        if (t % 40 == 0) fwrite(c.px, 1, sizeof c.px, f);
    }
    fclose(f);
    return 0;
}
