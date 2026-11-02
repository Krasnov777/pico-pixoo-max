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
constexpr uint32_t MIN_STEP_MS = 1500;
constexpr uint32_t BACKOFF_MS  = 60000;

Value   t_val;
Weather w_val;
Value   x_val[settings::EXTRA];
Status  st = Status::Off;
uint8_t next_slot = 0;          // 0 = temp, 1 = weather, 2.. = extras
uint32_t last_req = 0, backoff_until = 0;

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
    backoff_until = millis() + BACKOFF_MS;
    Serial.printf("[ha] %s (HTTP %d), pausing\n", status_text(), code);
}

int get(const char* path, String* body) {
    const auto& c = settings::get();
    String url = String(c.ha_url) + path;
    bool tls = url.startsWith("https://");
    HTTPClient http;
    http.setTimeout(TIMEOUT_MS);
    if (!(tls ? http.begin(secure, url) : http.begin(plain, url))) return HTTPC_ERROR_CONNECTION_FAILED;
    http.addHeader("Authorization", String("Bearer ") + c.ha_token);
    int code = http.GET();
    if (code > 0 && body) *body = http.getString();
    http.end();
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

bool slot_used(uint8_t s) {
    const auto& c = settings::get();
    if (s == 0) return c.ent_temp[0];
    if (s == 1) return c.ent_weather[0];
    return c.extra[s - 2].entity[0];
}

bool configured() {
    const auto& c = settings::get();
    if (!c.ha_url[0] || !c.ha_token[0]) return false;
    for (uint8_t s = 0; s < 2 + settings::EXTRA; s++) if (slot_used(s)) return true;
    return false;
}

}  // namespace

void begin() { reconfigure(); }

void reconfigure() {
    secure.setInsecure();      // LAN HA with a self-signed / private-CA cert is the norm
    t_val = Value{};
    w_val = Weather{};
    for (auto& v : x_val) v = Value{};
    next_slot = 0;
    last_req = backoff_until = 0;
    st = configured() ? Status::Connecting : Status::Off;
}

void tick() {
    if (!configured()) { st = Status::Off; return; }
    if (WiFi.status() != WL_CONNECTED) { st = Status::NoWifi; return; }
    if (st == Status::NoWifi) st = Status::Connecting;
    uint32_t now = millis();
    if (backoff_until && (int32_t)(now - backoff_until) < 0) return;
    backoff_until = 0;

    uint8_t used = 0;
    for (uint8_t s = 0; s < 2 + settings::EXTRA; s++) used += slot_used(s);
    // First round as fast as allowed, then spread a full round over poll_s.
    bool first_round = !t_val.ok && !w_val.ok;
    uint32_t step = first_round ? MIN_STEP_MS : settings::get().ha_poll_s * 1000UL / used;
    if (step < MIN_STEP_MS) step = MIN_STEP_MS;
    if (last_req && now - last_req < step) return;

    const auto& c = settings::get();
    for (uint8_t k = 0; k < 2 + settings::EXTRA; k++) {
        uint8_t s = next_slot;
        next_slot = (next_slot + 1) % (2 + settings::EXTRA);
        if (!slot_used(s)) continue;
        if (s == 0)      read_value(c.ent_temp, "OUT", t_val);
        else if (s == 1) read_weather(c.ent_weather);
        else             read_value(c.extra[s - 2].entity, c.extra[s - 2].label, x_val[s - 2]);
        break;
    }
    last_req = millis();
}

int test() {
    const auto& c = settings::get();
    if (!c.ha_url[0] || !c.ha_token[0]) return 0;
    if (WiFi.status() != WL_CONNECTED) return -1;
    int code = get("/api/", nullptr);
    if (code == 200) { st = Status::Ok; backoff_until = 0; last_req = 0; }
    else failure(code);
    return code;
}

const Value&   temp() { return t_val; }
const Weather& weather() { return w_val; }
const Value&   extra(int i) { return x_val[i]; }
Status         status() { return st; }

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
