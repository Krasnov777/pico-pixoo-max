#include "settings.h"
#include "secrets.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <string.h>
#include <ctype.h>

namespace settings {
namespace {

Config cfg;
const char* PATH = "/config.json";

void defaults() {
    memset(&cfg, 0, sizeof(cfg));
#ifdef WIFI_SSID
    strlcpy(cfg.wifi_ssid, WIFI_SSID, sizeof(cfg.wifi_ssid));
    strlcpy(cfg.wifi_pass, WIFI_PASSWORD, sizeof(cfg.wifi_pass));
#endif
    strlcpy(cfg.host, "pixoo", sizeof(cfg.host));
    strlcpy(cfg.tz, "CET-1CEST,M3.5.0,M10.5.0/3", sizeof(cfg.tz));   // Europe/Amsterdam
    strlcpy(cfg.ntp, "pool.ntp.org", sizeof(cfg.ntp));
    cfg.h24          = true;
    cfg.ha_poll_s    = 60;
    cfg.bright       = 20;
    cfg.theme        = GREEN;
    cfg.color[0] = 0x3d; cfg.color[1] = 0xc8; cfg.color[2] = 0xff;   // cyan
    // clock 60 s, climate 30 s, GIFs 60 s, each game 30 s
    static const uint16_t SECS[S_COUNT] = {60, 30, 60, 30, 30, 30, 30};
    for (int i = 0; i < S_COUNT; i++) { cfg.scr_on[i] = true; cfg.scr_s[i] = SECS[i]; }
    cfg.bell_s       = 20;
    cfg.door_s       = 8;
    cfg.door_closed  = true;
    cfg.scanlines    = true;
    cfg.secbar       = true;
    cfg.night_from   = 23;
    cfg.night_to     = 7;
    cfg.night_bright = 2;
    cfg.gif_s        = 15;
    cfg.gif_tint     = false;
}

template <size_t N>
bool str(JsonVariantConst v, char (&dst)[N], bool keep_if_empty = false) {
    if (!v.is<const char*>()) return false;
    const char* s = v.as<const char*>();
    if (keep_if_empty && !s[0]) return false;
    if (!strcmp(dst, s)) return false;
    strlcpy(dst, s, N);
    return true;
}

template <typename T>
bool num(JsonVariantConst v, T& dst, long lo, long hi) {
    if (!v.is<long>() && !v.is<bool>()) return false;
    long x = v.is<bool>() ? (long)v.as<bool>() : v.as<long>();
    if (x < lo) x = lo;
    if (x > hi) x = hi;
    if ((long)dst == x) return false;
    dst = (T)x;
    return true;
}

// "#rrggbb" -> rgb; anything else is ignored.
bool hex_color(JsonVariantConst v, uint8_t (&dst)[3]) {
    if (!v.is<const char*>()) return false;
    const char* s = v.as<const char*>();
    if (s[0] == '#') s++;
    if (strlen(s) != 6) return false;
    for (const char* c = s; *c; c++) if (!isxdigit((unsigned char)*c)) return false;
    unsigned long x = strtoul(s, nullptr, 16);
    uint8_t n[3] = {(uint8_t)(x >> 16), (uint8_t)(x >> 8), (uint8_t)x};
    if (!memcmp(n, dst, 3)) return false;
    memcpy(dst, n, 3);
    return true;
}

bool flag(JsonVariantConst v, bool& dst) {
    if (!v.is<bool>()) return false;
    if (dst == v.as<bool>()) return false;
    dst = v.as<bool>();
    return true;
}

}  // namespace

const Config& get() { return cfg; }

void to_json(JsonDocument& d, bool with_secrets) {
    d["wifi"]["ssid"] = cfg.wifi_ssid;
    d["wifi"]["pass"] = with_secrets ? cfg.wifi_pass : "";
    d["wifi"]["pass_set"] = cfg.wifi_pass[0] != 0;
    d["wifi"]["host"] = cfg.host;
    d["time"]["tz"]  = cfg.tz;
    d["time"]["ntp"] = cfg.ntp;
    d["time"]["h24"] = cfg.h24;
    d["ha"]["url"]     = cfg.ha_url;
    d["ha"]["token"]   = with_secrets ? cfg.ha_token : "";
    d["ha"]["token_set"] = cfg.ha_token[0] != 0;
    d["ha"]["temp"]    = cfg.ent_temp;
    d["ha"]["hum"]     = cfg.ent_hum;
    d["ha"]["weather"] = cfg.ent_weather;
    d["ha"]["poll_s"]  = cfg.ha_poll_s;
    JsonArray rs = d["ha"]["rooms"].to<JsonArray>();
    for (auto& r : cfg.room) {
        JsonObject o = rs.add<JsonObject>();
        o["label"] = r.label;
        o["temp"]  = r.temp;
        o["hum"]   = r.hum;
    }
    JsonObject n = d["notify"].to<JsonObject>();
    n["bell"] = cfg.ent_bell;   n["door"] = cfg.ent_door;
    n["bell_s"] = cfg.bell_s;   n["door_s"] = cfg.door_s;   n["closed"] = cfg.door_closed;
    JsonObject ds = d["display"].to<JsonObject>();
    ds["bright"] = cfg.bright;     ds["theme"] = cfg.theme;      ds["scanlines"] = cfg.scanlines;
    char hex[8];
    snprintf(hex, sizeof(hex), "#%02x%02x%02x", cfg.color[0], cfg.color[1], cfg.color[2]);
    ds["color"] = hex;
    ds["secbar"] = cfg.secbar;
    ds["night_from"] = cfg.night_from; ds["night_to"] = cfg.night_to; ds["night_bright"] = cfg.night_bright;
    ds["gif_s"] = cfg.gif_s;         ds["gif_tint"] = cfg.gif_tint;
    JsonArray rot = ds["rotation"].to<JsonArray>();
    for (int i = 0; i < S_COUNT; i++) {
        JsonObject o = rot.add<JsonObject>();
        o["on"] = cfg.scr_on[i];
        o["s"]  = cfg.scr_s[i];
    }
}

uint8_t apply(JsonVariantConst p) {
    uint8_t ch = 0;
    JsonVariantConst w = p["wifi"], t = p["time"], h = p["ha"], ds = p["display"];
    if (str(w["ssid"], cfg.wifi_ssid) | str(w["pass"], cfg.wifi_pass, true) | str(w["host"], cfg.host)) ch |= CH_WIFI;
    if (str(t["tz"], cfg.tz) | str(t["ntp"], cfg.ntp)) ch |= CH_TIME;
    if (flag(t["h24"], cfg.h24)) ch |= CH_DISPLAY;
    bool hc = str(h["url"], cfg.ha_url) | str(h["token"], cfg.ha_token, true) | str(h["temp"], cfg.ent_temp)
            | str(h["hum"], cfg.ent_hum) | str(h["weather"], cfg.ent_weather) | num(h["poll_s"], cfg.ha_poll_s, 10, 3600);
    // strip a trailing slash from the URL
    size_t ul = strlen(cfg.ha_url);
    if (ul && cfg.ha_url[ul - 1] == '/') cfg.ha_url[ul - 1] = 0;
    JsonArrayConst rs = h["rooms"];
    for (int i = 0; i < ROOMS && i < (int)rs.size(); i++)
        hc |= str(rs[i]["label"], cfg.room[i].label) | str(rs[i]["temp"], cfg.room[i].temp) | str(rs[i]["hum"], cfg.room[i].hum);
    JsonArrayConst ex = h["extra"];                 // config from 0.3.x: four temperature sensors
    if (rs.isNull())
        for (int i = 0; i < ROOMS && i < (int)ex.size(); i++)
            hc |= str(ex[i]["entity"], cfg.room[i].temp) | str(ex[i]["label"], cfg.room[i].label);
    JsonVariantConst n = p["notify"];
    hc |= str(n["bell"], cfg.ent_bell) | str(n["door"], cfg.ent_door);
    if (hc) ch |= CH_HA;
    if (num(n["bell_s"], cfg.bell_s, 3, 120) | num(n["door_s"], cfg.door_s, 2, 120) | flag(n["closed"], cfg.door_closed))
        ch |= CH_DISPLAY;
    if (num(ds["bright"], cfg.bright, 0, 30) | num(ds["theme"], cfg.theme, 0, CUSTOM) | hex_color(ds["color"], cfg.color) | flag(ds["scanlines"], cfg.scanlines)
        | flag(ds["secbar"], cfg.secbar) | num(ds["night_from"], cfg.night_from, 0, 23)
        | num(ds["night_to"], cfg.night_to, 0, 23) | num(ds["night_bright"], cfg.night_bright, 0, 30)
        | num(ds["gif_s"], cfg.gif_s, 3, 250) | flag(ds["gif_tint"], cfg.gif_tint))
        ch |= CH_DISPLAY;
    JsonArrayConst rot = ds["rotation"];
    for (int i = 0; i < S_COUNT && i < (int)rot.size(); i++)
        if (flag(rot[i]["on"], cfg.scr_on[i]) | num(rot[i]["s"], cfg.scr_s[i], 5, 3600)) ch |= CH_DISPLAY;
    bool any = false;
    for (int i = 0; i < S_COUNT; i++) any |= cfg.scr_on[i];
    if (!any) cfg.scr_on[S_CLOCK] = true;
    return ch;
}

bool save() {
    JsonDocument d;
    to_json(d, true);
    File f = LittleFS.open(PATH, "w");
    if (!f) return false;
    serializeJson(d, f);
    f.close();
    return true;
}

void begin() {
    defaults();
    if (!LittleFS.begin()) {
        Serial.println("[settings] formatting LittleFS");
        LittleFS.format();
        LittleFS.begin();
    }
    File f = LittleFS.open(PATH, "r");
    if (!f) { Serial.println("[settings] no config, using defaults"); return; }
    JsonDocument d;
    bool ok = !deserializeJson(d, f);
    f.close();
    if (!ok) { Serial.println("[settings] config unreadable, using defaults"); return; }
    apply(d.as<JsonVariantConst>());
    if (d["ha"]["rooms"].isNull()) { Serial.println("[settings] migrated the 0.3 config"); save(); }
}

void factory_reset() {
    LittleFS.remove(PATH);
    defaults();
}

}  // namespace settings
