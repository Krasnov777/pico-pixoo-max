// Settings: one struct, stored as /config.json on LittleFS, edited from the
// web page (GET/POST /api/config). JSON layout:
//   wifi.{ssid,pass,host}  time.{tz,ntp,h24}
//   ha.{url,token,temp,weather,poll_s,extra[{entity,label}]}
//   display.{bright,theme,scanlines,screens,dwell_s,secbar,night_from,night_to,night_bright,gif_s,gif_tint}
#pragma once
#include <stdint.h>
#include <ArduinoJson.h>

namespace settings {

constexpr int EXTRA = 4;

enum Theme : uint8_t { GREEN, AMBER, WHITE, COLOR };
enum Screen : uint8_t { S_CLOCK, S_TEMP, S_WEATHER, S_SENSORS, S_GIF, S_COUNT };

struct Config {
    char wifi_ssid[33], wifi_pass[65], host[24];
    char tz[48], ntp[48];
    bool h24;
    char ha_url[96], ha_token[256], ent_temp[64], ent_weather[64];
    struct { char entity[64]; char label[8]; } extra[EXTRA];   // label shown as max 4 characters
    uint16_t ha_poll_s;
    uint8_t bright, theme, screens, dwell_s;
    bool scanlines, secbar;
    uint8_t gif_s;                              // seconds per GIF on the GIFS screen
    bool gif_tint;                              // phosphor-tint GIFs too (default: full colour)
    uint8_t night_from, night_to, night_bright;   // hours; from == to = no night window
};

void begin();                   // mount LittleFS, load (or default) the config
const Config& get();
void to_json(JsonDocument& doc, bool with_secrets);
// Merge a (partial) JSON patch; empty strings for wifi.pass / ha.token keep the
// stored secret. Returns a bitmask of what changed.
enum Changed : uint8_t { CH_WIFI = 1, CH_TIME = 2, CH_HA = 4, CH_DISPLAY = 8 };
uint8_t apply(JsonVariantConst patch);
bool save();
void factory_reset();

}  // namespace settings
