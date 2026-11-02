#include "web_server.h"
#include "web_page.h"
#include "secrets.h"
#include "settings.h"
#include "ha.h"
#include "ui.h"
#include "panel.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <time.h>

namespace web {
namespace {

WebServer server(80);
std::function<void(uint8_t)> changed_cb;
uint32_t last_req = 0;

// Answer only requests addressed to this device (DNS-rebinding guard) and
// refuse state changes started by another site (CSRF): the browser would
// otherwise replay a cached Basic-auth login.
bool host_allowed(String h) {
    int colon = h.indexOf(':');
    if (colon >= 0) h = h.substring(0, colon);
    h.toLowerCase();
    String name = settings::get().host;
    name.toLowerCase();
    return h.isEmpty() || h == WiFi.localIP().toString() || h == WiFi.softAPIP().toString()
        || h == name || h == name + ".local";
}

bool request_allowed() {
    if (!host_allowed(server.hostHeader())) return false;
    if (server.method() != HTTP_GET && server.hasHeader("Origin")) {
        String o = server.header("Origin");
        int s = o.indexOf("://");
        if (s < 0 || !host_allowed(o.substring(s + 3))) return false;
    }
    return true;
}

// Every route: guard, then HTTP Basic auth (credentials in secrets.h).
bool auth() {
    last_req = millis();
    if (!request_allowed()) { server.send(403, "text/plain", "Forbidden"); return false; }
    if (server.authenticate(WEB_USER, WEB_PASSWORD)) return true;
    server.requestAuthentication(BASIC_AUTH, "PIXOO");
    return false;
}

void send_json(JsonDocument& d, int code = 200) {
    String s;
    serializeJson(d, s);
    server.send(code, "application/json", s);
}

void h_config_get() {
    if (!auth()) return;
    JsonDocument d;
    settings::to_json(d, false);
    send_json(d);
}

void h_config_post() {
    if (!auth()) return;
    JsonDocument in;
    if (deserializeJson(in, server.arg("plain"))) { server.send(400, "text/plain", "bad json"); return; }
    uint8_t ch = settings::apply(in.as<JsonVariantConst>());
    if (ch) settings::save();
    JsonDocument cfg, d;
    settings::to_json(cfg, false);
    d["config"] = cfg;
    d["restart"] = (ch & settings::CH_WIFI) != 0;
    send_json(d);
    if (ch && changed_cb) changed_cb(ch);
}

void h_state() {
    if (!auth()) return;
    JsonDocument d;
    d["version"] = FW_VERSION;
    d["uptime"]  = millis() / 1000;
    bool sta = WiFi.status() == WL_CONNECTED;
    d["wifi"] = sta ? WiFi.SSID() : String("hotspot");
    d["ip"]   = sta ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    d["rssi"] = sta ? WiFi.RSSI() : 0;
    d["host"] = settings::get().host;
    d["ha"]   = ha::status_text();
    d["panel_ok"] = panel::link_ok();
    d["frames"] = panel::frames_sent();
    d["heap"] = rp2040.getFreeHeap();
    time_t t = time(nullptr);
    if (t > 1700000000) {
        struct tm tm;
        localtime_r(&t, &tm);
        char buf[12];
        strftime(buf, sizeof(buf), "%H:%M:%S", &tm);
        d["time"] = buf;
    }
    JsonArray ex = d["extra"].to<JsonArray>();
    for (int i = 0; i < settings::EXTRA; i++) ex.add(ha::extra(i).text);
    send_json(d);
}

void h_frame() {
    if (!auth()) return;
    static const char HEX_[] = "0123456789abcdef";
    const Canvas& c = ui::last();
    String s;
    s.reserve(sizeof(c.px) * 2);
    for (size_t i = 0; i < sizeof(c.px); i++) { s += HEX_[c.px[i] >> 4]; s += HEX_[c.px[i] & 15]; }
    server.send(200, "text/plain", s);
}

}  // namespace

void begin(std::function<void(uint8_t)> on_change) {
    changed_cb = on_change;
    server.collectHeaders("Origin");
    server.on("/", HTTP_GET, [] { if (auth()) server.send(200, "text/html", INDEX_HTML); });
    server.on("/api/config", HTTP_GET, h_config_get);
    server.on("/api/config", HTTP_POST, h_config_post);
    server.on("/api/state", HTTP_GET, h_state);
    server.on("/api/frame", HTTP_GET, h_frame);
    server.on("/api/screen", HTTP_POST, [] {
        if (!auth()) return;
        ui::show(server.arg("n").toInt());
        server.send(200, "application/json", "{}");
    });
    server.on("/api/brightness", HTTP_POST, [] {
        if (!auth()) return;
        panel::set_brightness(server.arg("v").toInt());     // live preview; Save persists
        server.send(200, "application/json", "{}");
    });
    // Power test: /api/test?p=white|red|green|blue|off&b=0..30 (auto-off after 2 min)
    server.on("/api/test", HTTP_POST, [] {
        if (!auth()) return;
        String p = server.arg("p");
        uint8_t b = server.hasArg("b") ? server.arg("b").toInt() : 30;
        if (p == "off") ui::clear_test();
        else {
            RGB c = p == "red" ? RGB{255, 0, 0} : p == "green" ? RGB{0, 255, 0} : p == "blue" ? RGB{0, 0, 255} : RGB{255, 255, 255};
            ui::set_test(c, b, 120000);
        }
        server.send(200, "application/json", "{}");
    });
    server.on("/api/ha/test", HTTP_POST, [] {
        if (!auth()) return;
        int code = ha::test();
        server.send(200, "application/json", String("{\"code\":") + code + "}");
    });
    server.on("/api/restart", HTTP_POST, [] {
        if (!auth()) return;
        server.send(200, "application/json", "{}");
        delay(300);
        rp2040.reboot();
    });
    server.on("/api/reset", HTTP_POST, [] {
        if (!auth()) return;
        settings::factory_reset();
        server.send(200, "application/json", "{}");
        delay(300);
        rp2040.reboot();
    });
    // Captive-portal style: anything unknown goes to the page.
    server.onNotFound([] {
        server.sendHeader("Location", "http://" + (WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP()).toString() + "/");
        server.send(302, "text/plain", "");
    });
    server.begin();
}

void loop() { server.handleClient(); }
uint32_t last_request_ms() { return last_req; }

}  // namespace web
