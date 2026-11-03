#include "ha.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>

namespace ha {
namespace {

constexpr uint16_t TIMEOUT_MS  = 3000;
constexpr uint32_t BACKOFF_MS  = 60000;   // token rejected
constexpr uint32_t RETRY_MS    = 10000;   // HA unreachable: retry soon, the doorbell matters

constexpr uint32_t GAP_MS      = 300;     // between any two requests
constexpr uint32_t BELL_MS     = 2000;    // the doorbell's "visitor" sensor stays on ~15 s
constexpr uint32_t DOOR_MS     = 3000;    // a door is open for 4 s or more
constexpr uint8_t  SLOTS       = 3 + 2 * settings::ROOMS;   // temp, weather, hum, rooms (temp, hum)

Value   t_val, h_val;
Weather w_val;
Value   r_val[settings::ROOMS][2];
Status  st = Status::Off;
uint8_t next_slot = 0;
bool first_round = true;        // after boot / a settings change: read everything quickly once
uint32_t last_req = 0, last_round = 0, backoff_until = 0;
uint16_t req_ms = 0;
volatile Event event = Event::None;

// A watched binary_sensor: only clean off->on / on->off transitions count, so
// HA restarts and "unavailable" never fire a notification.
struct Watch {
    int8_t on = -1;             // -1 = unknown
    uint32_t next = 0;
};
Watch bell, door;

WiFiClient       plain;
WiFiClientSecure secure;

// The 3x5 font is ASCII; '*' draws a degree sign.
void ascii_unit(char* dst, size_t cap, const char* src) {
    size_t o = 0;
    for (; *src && o + 1 < cap; src++) {
        uint8_t c = (uint8_t)*src;
        if (c == 0xC2 && (uint8_t)src[1] == 0xB0) { dst[o++] = '*'; src++; continue; }   // UTF-8 °
        if (c >= 0x20 && c < 0x80 && c != ' ') dst[o++] = (char)c;
    }
    dst[o] = 0;
}

void fmt_value(Value& v, const char* state, const char* unit) {
    v.ok = true;
    v.numeric = false;
    if (!strcmp(state, "unavailable")) { strlcpy(v.text, "N/A", sizeof(v.text)); return; }
    if (!strcmp(state, "unknown") || !state[0]) { strlcpy(v.text, "?", sizeof(v.text)); return; }
    char* end = nullptr;
    float f = strtof(state, &end);
    char u[8];
    ascii_unit(u, sizeof(u), unit);
    if (end != state && *end == 0) {
        v.num = f;
        v.numeric = true;
        // No %f: the Pico's newlib-nano printf has no float support.
        bool dec = fabsf(f) < 10 && f != (float)(int)f;
        long n = lroundf(dec ? f * 10 : f);
        if (dec) snprintf(v.text, sizeof(v.text), "%s%ld.%ld%s", n < 0 ? "-" : "", labs(n) / 10, labs(n) % 10, u);
        else     snprintf(v.text, sizeof(v.text), "%ld%s", n, u);
    } else {
        strlcpy(v.text, state, sizeof(v.text));
    }
}

void failure(int code) {
    if (code == 401 || code == 403) st = Status::AuthError;
    else if (code < 0)              st = Status::Unreachable;
    else return;
    backoff_until = millis() + (code < 0 ? RETRY_MS : BACKOFF_MS);
    Serial.printf("[ha] %s (HTTP %d), pausing\n", status_text(), code);
}

int get(const char* path, String* body) {
    const auto& c = settings::get();
    String url = String(c.ha_url) + path;
    bool tls = url.startsWith("https://");
    HTTPClient http;
    http.setTimeout(TIMEOUT_MS);
    uint32_t t0 = millis();
    if (!(tls ? http.begin(secure, url) : http.begin(plain, url))) return HTTPC_ERROR_CONNECTION_FAILED;
    http.addHeader("Authorization", String("Bearer ") + c.ha_token);
    int code = http.GET();
    if (code > 0 && body) *body = http.getString();
    http.end();
    req_ms = millis() - t0;
    return code;
}

bool read_state(const char* entity, JsonDocument& doc, const JsonDocument& filter) {
    String body;
    int code = get((String("/api/states/") + entity).c_str(), &body);
    if (code != 200) {
        Serial.printf("[ha] %s -> HTTP %d\n", entity, code);
        failure(code);
        return false;
    }
    if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
    st = Status::Ok;
    return true;
}

void read_value(const char* entity, const char* label, Value& v) {
    JsonDocument filter, doc;
    filter["state"] = true;
    filter["attributes"]["unit_of_measurement"] = true;
    filter["attributes"]["friendly_name"] = true;
    if (!read_state(entity, doc, filter)) { v.ok = false; strlcpy(v.text, "ERR", sizeof(v.text)); return; }
    fmt_value(v, doc["state"] | "", doc["attributes"]["unit_of_measurement"] | "");
    strlcpy(v.name, label && label[0] ? label : (doc["attributes"]["friendly_name"] | entity), sizeof(v.name));
}

void read_weather(const char* entity) {
    JsonDocument filter, doc;
    filter["state"] = true;
    for (const char* k : {"temperature", "temperature_unit", "humidity", "wind_speed", "wind_speed_unit"})
        filter["attributes"][k] = true;
    if (!read_state(entity, doc, filter)) { w_val.ok = false; return; }
    JsonObjectConst a = doc["attributes"];
    strlcpy(w_val.condition, doc["state"] | "", sizeof(w_val.condition));
    w_val.temp = a["temperature"] | 0.0f;
    char u[8];
    ascii_unit(u, sizeof(u), a["temperature_unit"] | "C");
    strlcpy(w_val.unit, u[0] == '*' ? u + 1 : u, sizeof(w_val.unit));
    w_val.humidity = a["humidity"].is<float>() ? (int)lroundf(a["humidity"].as<float>()) : -1;
    w_val.wind = a["wind_speed"] | -1.0f;
    ascii_unit(w_val.wind_unit, sizeof(w_val.wind_unit), a["wind_speed_unit"] | "");
    w_val.ok = true;
}

void read_watch(const char* entity, Watch& w, Event on_ev, Event off_ev) {
    JsonDocument filter, doc;
    filter["state"] = true;
    if (!read_state(entity, doc, filter)) { w.on = -1; return; }
    const char* s = doc["state"] | "";
    int8_t on = !strcmp(s, "on") ? 1 : !strcmp(s, "off") ? 0 : -1;
    if (w.on >= 0 && on >= 0 && on != w.on) {
        Event e = on ? on_ev : off_ev;
        if (e != Event::None) {
            event = e;
            Serial.printf("[ha] %s -> %s\n", entity, s);
        }
    }
    w.on = on;
}

const char* slot_entity(uint8_t s) {
    const auto& c = settings::get();
    if (s == 0) return c.ent_temp;
    if (s == 1) return c.ent_weather;
    if (s == 2) return c.ent_hum;
    s -= 3;
    return s & 1 ? c.room[s / 2].hum : c.room[s / 2].temp;
}

bool configured() {
    const auto& c = settings::get();
    if (!c.ha_url[0] || !c.ha_token[0]) return false;
    for (uint8_t s = 0; s < SLOTS; s++) if (slot_entity(s)[0]) return true;
    return c.ent_bell[0] || c.ent_door[0];
}

}  // namespace

void begin() { reconfigure(); }

void reconfigure() {
    secure.setInsecure();      // LAN HA with a self-signed / private-CA cert is the norm
    t_val = Value{};
    h_val = Value{};
    w_val = Weather{};
    for (auto& r : r_val) r[0] = r[1] = Value{};
    bell = Watch{};
    door = Watch{};
    door.next = millis() + 1000;    // interleave with the doorbell
    next_slot = 0;
    first_round = true;
    last_req = last_round = backoff_until = 0;
    st = configured() ? Status::Connecting : Status::Off;
}

void tick() {
    if (!configured()) { st = Status::Off; return; }
    if (WiFi.status() != WL_CONNECTED) { st = Status::NoWifi; return; }
    if (st == Status::NoWifi) st = Status::Connecting;
    uint32_t now = millis();
    if (backoff_until && (int32_t)(now - backoff_until) < 0) return;
    backoff_until = 0;
    if (last_req && now - last_req < GAP_MS) return;
    const auto& c = settings::get();

    // Doorbell and door first: they must be quick.
    if (c.ent_bell[0] && (int32_t)(now - bell.next) >= 0) {
        bell.next = now + BELL_MS;
        read_watch(c.ent_bell, bell, Event::Doorbell, Event::None);
        last_req = millis();
        return;
    }
    if (c.ent_door[0] && (int32_t)(now - door.next) >= 0) {
        door.next = now + DOOR_MS;
        read_watch(c.ent_door, door, Event::DoorOpen, Event::DoorClosed);
        last_req = millis();
        return;
    }

    uint8_t used = 0;
    for (uint8_t s = 0; s < SLOTS; s++) used += slot_entity(s)[0] != 0;
    if (!used) return;
    // First round as fast as allowed, then spread a full round over poll_s.
    uint32_t step = first_round ? 1000 : settings::get().ha_poll_s * 1000UL / used;
    if (step < 1000) step = 1000;
    if (last_round && now - last_round < step) return;

    for (uint8_t k = 0; k < SLOTS; k++) {
        uint8_t s = next_slot;
        next_slot = (next_slot + 1) % SLOTS;
        if (!next_slot) first_round = false;
        const char* e = slot_entity(s);
        if (!e[0]) continue;
        if (s == 0)      read_value(e, "OUT", t_val);
        else if (s == 1) read_weather(e);
        else if (s == 2) read_value(e, "HUM", h_val);
        else {
            int r = (s - 3) / 2;
            read_value(e, c.room[r].label, r_val[r][(s - 3) & 1]);
        }
        break;
    }
    last_req = last_round = millis();
}

int test() {
    const auto& c = settings::get();
    if (!c.ha_url[0] || !c.ha_token[0]) return 0;
    if (WiFi.status() != WL_CONNECTED) return -1;
    int code = get("/api/", nullptr);
    if (code == 200) { st = Status::Ok; backoff_until = 0; last_req = last_round = 0; }
    else failure(code);
    return code;
}

Event take_event() {
    Event e = event;
    event = Event::None;
    return e;
}

const Value& humidity() {
    static Value v;
    if (h_val.ok || !w_val.ok || w_val.humidity < 0) return h_val;
    v.ok = v.numeric = true;
    v.num = w_val.humidity;
    snprintf(v.text, sizeof(v.text), "%d%%", w_val.humidity);
    return v;
}

const Value&   temp() { return t_val; }
const Weather& weather() { return w_val; }
const Value&   room_temp(int i) { return r_val[i][0]; }
const Value&   room_hum(int i) { return r_val[i][1]; }
Status         status() { return st; }
uint16_t       last_ms() { return req_ms; }

const char* status_text() {
    switch (st) {
        case Status::Off:         return "not configured";
        case Status::NoWifi:      return "no wifi";
        case Status::Connecting:  return "connecting";
        case Status::Ok:          return "ok";
        case Status::AuthError:   return "token rejected";
        case Status::Unreachable: return "unreachable";
    }
    return "?";
}

}  // namespace ha
