// Settings: one struct, stored as /config.json on LittleFS, edited from the
// web page (GET/POST /api/config). JSON layout:
//   wifi.{ssid,pass,host}  time.{tz,ntp,h24}
//   ha.{url,token,temp,hum,weather,poll_s,rooms[{label,temp,hum}]}
//   notify.{bell,door,bell_s,door_s,closed}
//   display.{bright,theme,color ("#rrggbb", theme CUSTOM),scanlines,secbar,night_from,night_to,night_bright,
//            gif_s,gif_tint,rotation[{on,s}] (one per screen)}
#pragma once
#include <stdint.h>
#include <ArduinoJson.h>

namespace settings {

constexpr int ROOMS = 4;

enum Theme : uint8_t { GREEN, AMBER, WHITE, COLOR, CUSTOM };   // CUSTOM: tint in `color`, never on GIFs
enum Screen : uint8_t { S_CLOCK, S_CLIMATE, S_GIF, S_SNAKE, S_BLOCKS, S_SHOOTER, S_MAZE, S_COUNT };   // games: S_SNAKE + games::Id

struct Config {
    char wifi_ssid[33], wifi_pass[65], host[24];
    char tz[48], ntp[48];
    bool h24;
    char ha_url[96], ha_token[256], ent_temp[64], ent_hum[64], ent_weather[64];
    struct { char label[8]; char temp[64]; char hum[64]; } room[ROOMS];   // label shown as max 4 characters
    uint16_t ha_poll_s;
    char ent_bell[64], ent_door[64];            // binary_sensors watched for notifications
    uint8_t bell_s, door_s;                     // how long each notification stays up
    bool door_closed;                           // also show "door closed"
    uint8_t bright, theme;
    uint8_t color[3];                           // CUSTOM theme tint (RGB)
    bool scr_on[S_COUNT];
    uint16_t scr_s[S_COUNT];                    // seconds each screen stays in the rotation
    bool scanlines, secbar;
    uint8_t gif_s;                              // seconds per GIF on the GIFS screen
    bool gif_tint;                              // phosphor-tint GIFs too (default: full colour)
    uint8_t night_from, night_to, night_bright; // hours; from == to = no night window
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
