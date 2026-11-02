// PIXOO-MAX firmware: a Pico W driving a Divoom Pixoo-Max LED board.
//
// Core 0 (setup/loop):  WiFi or setup hotspot, web page, Home Assistant,
//                       NTP time, OTA, rendering the screens at ~25 fps.
// Core 1 (setup1/loop1): panel link, streaming every frame to the LED
//                       board at 50 Hz (panel.cpp).
#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ArduinoOTA.h>
#include <time.h>

#include "secrets.h"
#include "settings.h"
#include "panel.h"
#include "ha.h"
#include "ui.h"
#include "gifs.h"
#include "gfx.h"
#include "web_server.h"

namespace {

constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;
constexpr uint32_t RETRY_MS           = 2UL * 60 * 1000;   // hotspot: retry the network every 2 min
constexpr uint8_t  JOIN_ATTEMPTS      = 3;                  // failed joins before the setup hotspot opens
constexpr uint32_t FRAME_MS           = 40;

enum class Net : uint8_t { Connecting, Online, Hotspot };
Net      net = Net::Connecting;
uint32_t net_since = 0;
uint8_t  join_fails = 0;
bool     was_online = false;      // after the first successful join, never fall back to the hotspot
DNSServer dns;
char ap_name[20];
bool services_up = false;
bool after_test = false;

// Where core 0 is, for the heartbeat that core 1 prints (finds hangs).
volatile const char* stage = "BOOT";
volatile uint32_t loops = 0;
#define STAGE(s) (stage = (s))

void apply_time() {
    setenv("TZ", settings::get().tz, 1);
    tzset();
}

void start_sta() {
    const auto& c = settings::get();
    WiFi.mode(WIFI_STA);
    WiFi.noLowPowerMode();          // power save drops incoming connections on the Pico W
    WiFi.setHostname(c.host);
    WiFi.begin(c.wifi_ssid, c.wifi_pass);
    net = Net::Connecting;
    net_since = millis();
    ui::set_boot(ui::Boot::Connecting, c.wifi_ssid);
    Serial.printf("[wifi] joining %s\n", c.wifi_ssid);
}

void start_hotspot() {
    dns.stop();
    WiFi.disconnect();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ap_name);
    dns.start(53, "*", WiFi.softAPIP());
    net = Net::Hotspot;
    net_since = millis();
    char info[48];
    snprintf(info, sizeof(info), "JOIN %s  OPEN %s", ap_name, WiFi.softAPIP().toString().c_str());
    ui::set_boot(ui::Boot::Setup, info);
    Serial.printf("[wifi] hotspot %s at %s\n", ap_name, WiFi.softAPIP().toString().c_str());
}

void on_online() {
    const auto& c = settings::get();
    dns.stop();
    net = Net::Online;
    join_fails = 0;
    was_online = true;
    Serial.printf("[wifi] online, %s\n", WiFi.localIP().toString().c_str());
    STAGE("NTP");
    NTP.begin(c.ntp);
    if (!services_up) {
        // No mDNS: LEAmDNS hangs MDNS.begin() on the Pico W here, and .local names
        // don't cross VLANs anyway. OTA and the web page are used by IP.
        STAGE("OTA");
        ArduinoOTA.setHostname(c.host);
        ArduinoOTA.setPassword(OTA_PASSWORD);
        // The whole upload runs inside ArduinoOTA.handle(); keep the watchdog fed
        // or it reboots the device halfway through (seen at 30-60 %).
        ArduinoOTA.onStart([] { rp2040.wdt_reset(); });
        ArduinoOTA.onProgress([](unsigned int, unsigned int) { rp2040.wdt_reset(); });
        ArduinoOTA.begin(false);
        services_up = true;
    }
    Serial.println("[wifi] services up");
    ui::set_boot(ui::Boot::Online, WiFi.localIP().toString().c_str());
}

void net_tick() {
    switch (net) {
        case Net::Connecting:
            if (WiFi.status() == WL_CONNECTED) on_online();
            else if (millis() - net_since > CONNECT_TIMEOUT_MS) {
                join_fails++;
                Serial.printf("[wifi] join failed (status %d), attempt %u\n", (int)WiFi.status(), join_fails);
                if (was_online || join_fails < JOIN_ATTEMPTS) { WiFi.disconnect(); start_sta(); }
                else start_hotspot();
            }
            break;
        case Net::Online:
            if (WiFi.status() != WL_CONNECTED) start_sta();
            break;
        case Net::Hotspot:
            dns.processNextRequest();
            // Retry the saved network now and then, unless someone is using the setup page.
            if (settings::get().wifi_ssid[0] && millis() - net_since > RETRY_MS
                && millis() - web::last_request_ms() > RETRY_MS)
                start_sta();
            break;
    }
}

// Brightness: the configured level, or the night level inside the night window.
void brightness_tick() {
    const auto& c = settings::get();
    uint8_t level = c.bright;
    if (ui::test_active(&level)) { panel::set_brightness(level); after_test = true; return; }
    time_t t = time(nullptr);
    if (t > 1700000000 && c.night_from != c.night_to) {
        struct tm tm;
        localtime_r(&t, &tm);
        bool night = c.night_from < c.night_to ? (tm.tm_hour >= c.night_from && tm.tm_hour < c.night_to)
                                               : (tm.tm_hour >= c.night_from || tm.tm_hour < c.night_to);
        if (night) level = c.night_bright;
    }
    static uint8_t last = 255;
    if (after_test) { last = 255; after_test = false; }   // re-apply the normal level after a test
    if (level != last) {
        panel::set_brightness(level);
        last = level;
    }
}

void on_settings_changed(uint8_t ch) {
    if (ch & settings::CH_WIFI) { delay(500); rp2040.reboot(); }
    if (ch & settings::CH_TIME) { apply_time(); if (net == Net::Online) NTP.begin(settings::get().ntp); }
    if (ch & settings::CH_HA) ha::reconfigure();
}

}  // namespace

void setup() {
    Serial.begin(115200);
    settings::begin();
    gifs::begin();
    apply_time();
    const char* id = rp2040.getChipID();               // hex string; the last 4 digits name the hotspot
    snprintf(ap_name, sizeof(ap_name), "PIXOO-%s", id + (strlen(id) > 4 ? strlen(id) - 4 : 0));
    panel::set_brightness(settings::get().bright);
    ha::begin();
    web::begin(on_settings_changed);
    if (settings::get().wifi_ssid[0]) start_sta();
    else start_hotspot();
    // Any hang of core 0 (WiFi stack, a stuck request) reboots after 20 s.
    // Long enough for the worst blocking call (DNS lookup, 15 s).
    rp2040.wdt_begin(20000);
}

void loop() {
    loops++;
    rp2040.wdt_reset();
    STAGE("NET");    net_tick();
    STAGE("WEB");    web::loop();
    if (services_up) { STAGE("OTAH"); ArduinoOTA.handle(); }
    STAGE("HA");     ha::tick();
    STAGE("BRIGHT"); brightness_tick();
    STAGE("RENDER");
    static uint32_t log_t = 0;
    if (millis() - log_t > 5000) {
        log_t = millis();
        Serial.printf("[hb] t=%lus wifi=%d frames=%lu link=%d\n", millis() / 1000, (int)WiFi.status(),
                      panel::frames_sent(), panel::link_ok());
    }

    static uint32_t next = 0;
    uint32_t now = millis();
    if ((int32_t)(now - next) >= 0) {
        next = now + FRAME_MS;
        panel::present(ui::render(now).px);
    }
}

// ── core 1: the panel link ─────────────────────────────────────────────────────
void setup1() { panel::begin(); }
void loop1() {
    panel::loop();
    // Hang detector: if core 0 stops looping, show where on the panel itself
    // (USB serial is serviced by core 0, so it would be silent).
    static uint32_t seen = 0, since = 0;
    static Canvas hang;
    if (loops != seen) { seen = loops; since = millis(); return; }
    if (millis() - since > 3000) {
        hang.clear();
        hang.text(1, 1, "HANG", col::RED);
        hang.text(1, 9, (const char*)stage, col::WHITE);
        char t[12];
        snprintf(t, sizeof(t), "%lus", (millis() - since) / 1000);
        hang.text(1, 17, t, col::DIM);
        panel::present(hang.px);
    }
}
