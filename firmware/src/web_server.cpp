#include "web_server.h"
#include "web_page.h"
#include "secrets.h"
#include "settings.h"
#include "ha.h"
#include "ui.h"
#include "panel.h"
#include "gifs.h"
#include "icons.h"
#include "games.h"
#include "stream.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <time.h>

namespace web {
namespace {

WebServer server(80);
std::function<void(uint8_t)> changed_cb;
uint32_t last_req = 0;
bool safe = false;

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
    d["safe_mode"] = safe;
    d["streaming"] = stream::active(millis());
    d["ha_ms"] = ha::last_ms();
    d["panel_ok"] = panel::link_ok();
    d["screen"] = ui::current();
    int hg = games::human_game();
    d["game"]["playing"] = hg >= 0 ? games::name((games::Id)hg) : "";
    if (hg >= 0) {
        d["game"]["score"] = games::score((games::Id)hg);
        d["game"]["best"] = games::best((games::Id)hg);
    }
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
    JsonArray rs = d["rooms"].to<JsonArray>();
    for (int i = 0; i < settings::ROOMS; i++) {
        JsonArray r = rs.add<JsonArray>();
        r.add(ha::room_temp(i).text);
        r.add(ha::room_hum(i).text);
    }
    d["out"][0] = ha::temp().text;
    d["out"][1] = ha::humidity().text;
    send_json(d);
}

// ── GIF library ─────────────────────────────────────────────────────────────
File   up_file;
bool   up_ok = false;
String up_name, up_err;
size_t up_budget = 0, up_written = 0;

// "Party Time!.gif" -> "party_time"
String clean_name(String n) {
    if (n.endsWith(".gif") || n.endsWith(".GIF")) n.remove(n.length() - 4);
    n.toLowerCase();
    String o;
    for (size_t i = 0; i < n.length() && o.length() < 24; i++) {
        char c = n[i];
        o += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
    }
    return o;
}

void h_gif_upload() {
    HTTPUpload& u = server.upload();
    if (u.status == UPLOAD_FILE_START) {
        up_ok = false; up_err = ""; up_written = 0;
        if (!request_allowed() || !server.authenticate(WEB_USER, WEB_PASSWORD)) { up_err = "auth"; return; }
        up_name = clean_name(server.hasArg("name") ? server.arg("name") : u.filename);
        if (!gifs::valid_name(up_name.c_str())) { up_err = "bad name"; return; }
        JsonDocument d; gifs::list(d.to<JsonArray>());
        size_t existing = 0;
        for (JsonObject o : d.as<JsonArray>()) if (up_name == (const char*)o["name"]) existing = o["size"];
        if (!existing && d.as<JsonArray>().size() >= (size_t)gifs::MAX_FILES) { up_err = "too many GIFs"; return; }
        up_budget = gifs::budget_left() + existing;
        if (existing) gifs::remove(up_name.c_str());
        up_file = LittleFS.open(gifs::path(up_name.c_str()), "w");
        up_ok = (bool)up_file;
        if (!up_ok) up_err = "cannot write";
    } else if (u.status == UPLOAD_FILE_WRITE && up_ok) {
        if (up_written + u.currentSize > up_budget) {
            up_file.close(); gifs::remove(up_name.c_str()); up_ok = false; up_err = "no space left (OTA reserve)";
            return;
        }
        up_written += up_file.write(u.buf, u.currentSize);
    } else if (u.status == UPLOAD_FILE_END && up_ok) {
        up_file.close();
        int w, h;
        if (!gifs::check(up_name.c_str(), &w, &h)) { gifs::remove(up_name.c_str()); up_ok = false; up_err = "not a GIF up to 480x480"; }
    } else if (u.status == UPLOAD_FILE_ABORTED) {
        if (up_file) up_file.close();
        if (up_ok) gifs::remove(up_name.c_str());
        up_ok = false; up_err = "aborted";
    }
}

void h_gifs_list() {
    if (!auth()) return;
    JsonDocument d;
    gifs::list(d["files"].to<JsonArray>());
    d["budget_left"] = gifs::budget_left();
    FSInfo fi;
    LittleFS.info(fi);
    d["fs_total"] = fi.totalBytes;
    d["fs_used"] = fi.usedBytes;
    d["current"] = gifs::current();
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
        ui::show_manual(server.arg("n").toInt());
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
    server.on("/api/gifs", HTTP_GET, h_gifs_list);
    server.on("/api/gifs", HTTP_POST, [] {
        if (!auth()) return;
        if (up_err.length()) server.send(400, "application/json", String("{\"error\":\"") + up_err + "\"}");
        else                 server.send(200, "application/json", String("{\"name\":\"") + up_name + "\"}");
    }, h_gif_upload);
    server.on("/api/gifs/file", HTTP_GET, [] {
        if (!auth()) return;
        String n = server.arg("name");
        File f = gifs::valid_name(n.c_str()) ? LittleFS.open(gifs::path(n.c_str()), "r") : File();
        if (!f) { server.send(404, "text/plain", "no such GIF"); return; }
        server.streamFile(f, "image/gif");
        f.close();
    });
    server.on("/api/gifs/delete", HTTP_POST, [] {
        if (!auth()) return;
        bool ok = gifs::remove(server.arg("name").c_str());
        server.send(ok ? 200 : 404, "application/json", ok ? "{}" : "{\"error\":\"not found\"}");
    });
    // HA hook: /api/gifs/play?name=party&s=10 (name optional = next GIF; s default 10)
    server.on("/api/gifs/play", HTTP_POST, [] {
        if (!auth()) return;
        String n = server.arg("name");
        uint32_t s = server.hasArg("s") ? server.arg("s").toInt() : 10;
        if (n.length() && !gifs::valid_name(n.c_str())) { server.send(400, "application/json", "{\"error\":\"bad name\"}"); return; }
        ui::play_gif(n.c_str(), (s < 1 ? 1 : s > 600 ? 600 : s) * 1000UL);
        server.send(200, "application/json", "{}");
    });
    // Test the notifications: /api/notify?event=doorbell|open|closed, or ?clear=1
    server.on("/api/notify", HTTP_POST, [] {
        if (!auth()) return;
        String e = server.arg("event");
        if (server.hasArg("clear")) ui::notify_clear();
        else if (e == "doorbell") ui::notify(ha::Event::Doorbell);
        else if (e == "open")     ui::notify(ha::Event::DoorOpen);
        else if (e == "closed")   ui::notify(ha::Event::DoorClosed);
        else { server.send(400, "application/json", "{\"error\":\"event: doorbell, open or closed\"}"); return; }
        server.send(200, "application/json", "{}");
    });
    // Streaming from a computer: POST /api/stream -> {port, token}; ?stop=1 ends it
    server.on("/api/stream", HTTP_POST, [] {
        if (!auth()) return;
        if (server.hasArg("stop")) { stream::stop(); server.send(200, "application/json", "{}"); return; }
        const char* t = stream::start();
        server.send(200, "application/json", String("{\"port\":") + stream::PORT + ",\"token\":\"" + t + "\"}");
    });
    // Games: /api/game?game=snake|blocks|shooter|maze&dir=up|right|down|left takes the game over (or plays it)
    server.on("/api/game", HTTP_POST, [] {
        if (!auth()) return;
        String d = server.arg("dir"), g = server.hasArg("game") ? server.arg("game") : String("snake");
        int n = d == "up" ? 0 : d == "right" ? 1 : d == "down" ? 2 : d == "left" ? 3 : -1;
        int id = -1;
        for (int i = 0; i < games::COUNT; i++) if (g == games::name((games::Id)i)) id = i;
        if (n < 0 || id < 0) {
            server.send(400, "application/json", "{\"error\":\"game: snake, blocks, shooter or maze; dir: up, right, down or left\"}");
            return;
        }
        games::input((games::Id)id, (games::Dir)n);
        server.send(200, "application/json", String("{\"score\":") + games::score((games::Id)id) + ",\"best\":" + games::best((games::Id)id) + "}");
    });
    server.on("/api/icons", HTTP_GET, [] {
        if (!auth()) return;
        JsonDocument d;
        JsonArray n = d["notify"].to<JsonArray>(), w = d["weather"].to<JsonArray>();
        for (int i = 0; i < icons::count(); i++) {
            const char* nm = icons::name(i);
            if (icons::is_notification(i)) n.add(nm);
            else if (strncmp(nm, "m-", 2)) w.add(nm);
        }
        send_json(d);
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
void set_safe_mode(bool on) { safe = on; }
uint32_t last_request_ms() { return last_req; }

}  // namespace web
