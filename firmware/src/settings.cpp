#include "settings.h"
#include "secrets.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <string.h>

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
    cfg.screens      = (1 << S_CLOCK) | (1 << S_TEMP) | (1 << S_WEATHER);
    cfg.dwell_s      = 10;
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
    d["ha"]["weather"] = cfg.ent_weather;
    d["ha"]["poll_s"]  = cfg.ha_poll_s;
    JsonArray ex = d["ha"]["extra"].to<JsonArray>();
    for (auto& e : cfg.extra) {
        JsonObject o = ex.add<JsonObject>();
        o["entity"] = e.entity;
        o["label"]  = e.label;
    }
    JsonObject ds = d["display"].to<JsonObject>();
    ds["bright"] = cfg.bright;     ds["theme"] = cfg.theme;      ds["scanlines"] = cfg.scanlines;
    ds["screens"] = cfg.screens;   ds["dwell_s"] = cfg.dwell_s;  ds["secbar"] = cfg.secbar;
    ds["night_from"] = cfg.night_from; ds["night_to"] = cfg.night_to; ds["night_bright"] = cfg.night_bright;
    ds["gif_s"] = cfg.gif_s;         ds["gif_tint"] = cfg.gif_tint;
}

uint8_t apply(JsonVariantConst p) {
    uint8_t ch = 0;
    JsonVariantConst w = p["wifi"], t = p["time"], h = p["ha"], ds = p["display"];
    if (str(w["ssid"], cfg.wifi_ssid) | str(w["pass"], cfg.wifi_pass, true) | str(w["host"], cfg.host)) ch |= CH_WIFI;
    if (str(t["tz"], cfg.tz) | str(t["ntp"], cfg.ntp)) ch |= CH_TIME;
    if (flag(t["h24"], cfg.h24)) ch |= CH_DISPLAY;
    bool hc = str(h["url"], cfg.ha_url) | str(h["token"], cfg.ha_token, true) | str(h["temp"], cfg.ent_temp)
            | str(h["weather"], cfg.ent_weather) | num(h["poll_s"], cfg.ha_poll_s, 10, 3600);
    // strip a trailing slash from the URL
    size_t ul = strlen(cfg.ha_url);
    if (ul && cfg.ha_url[ul - 1] == '/') cfg.ha_url[ul - 1] = 0;
    JsonArrayConst ex = h["extra"];
    for (int i = 0; i < EXTRA && i < (int)ex.size(); i++)
        hc |= str(ex[i]["entity"], cfg.extra[i].entity) | str(ex[i]["label"], cfg.extra[i].label);
    if (hc) ch |= CH_HA;
    if (num(ds["bright"], cfg.bright, 0, 30) | num(ds["theme"], cfg.theme, 0, COLOR) | flag(ds["scanlines"], cfg.scanlines)
        | num(ds["screens"], cfg.screens, 0, (1 << S_COUNT) - 1) | num(ds["dwell_s"], cfg.dwell_s, 3, 120)
        | flag(ds["secbar"], cfg.secbar) | num(ds["night_from"], cfg.night_from, 0, 23)
        | num(ds["night_to"], cfg.night_to, 0, 23) | num(ds["night_bright"], cfg.night_bright, 0, 30)
        | num(ds["gif_s"], cfg.gif_s, 3, 300) | flag(ds["gif_tint"], cfg.gif_tint))
        ch |= CH_DISPLAY;
    if (!cfg.screens) cfg.screens = 1 << S_CLOCK;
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
    if (deserializeJson(d, f)) Serial.println("[settings] config unreadable, using defaults");
    else                       apply(d.as<JsonVariantConst>());
    f.close();
}

void factory_reset() {
    LittleFS.remove(PATH);
    defaults();
}

}  // namespace settings
