#include "gifs.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <AnimatedGIF.h>
#include <string.h>
#include <initializer_list>

namespace gifs {
namespace {

AnimatedGIF gif;
File        gf;
Canvas      cv;                 // composed 32x32 picture of the current GIF
bool        open_ok = false;
char        cur[28] = "";
uint32_t    next_frame_ms = 0;
int         canvas_w = 32, canvas_h = 32;

// ── file callbacks for AnimatedGIF ──────────────────────────────────────────
void* f_open(const char* fname, int32_t* size) {
    gf = LittleFS.open(fname, "r");
    if (!gf) return nullptr;
    *size = gf.size();
    return &gf;
}
void f_close(void* h) { static_cast<File*>(h)->close(); }
int32_t f_read(GIFFILE* p, uint8_t* buf, int32_t len) {
    File* f = static_cast<File*>(p->fHandle);
    if (p->iSize - p->iPos < len) len = p->iSize - p->iPos;
    if (len <= 0) return 0;
    int32_t n = f->read(buf, len);
    p->iPos = f->position();
    return n;
}
int32_t f_seek(GIFFILE* p, int32_t pos) {
    File* f = static_cast<File*>(p->fHandle);
    f->seek(pos);
    p->iPos = (int32_t)f->position();
    return p->iPos;
}

// One source line → the 32x32 canvas, sampling pixel centres (any size scales).
void f_draw(GIFDRAW* d) {
    int sy = d->iY + d->y;
    int r = sy * Canvas::H / canvas_h;
    if (r >= Canvas::H || (r * canvas_h + canvas_h / 2) / Canvas::H != sy) return;
    const uint8_t* pal = d->pPalette24;
    for (int x = 0; x < d->iWidth; x++) {
        int sx = d->iX + x;
        int c = sx * Canvas::W / canvas_w;
        if (c >= Canvas::W || (c * canvas_w + canvas_w / 2) / Canvas::W != sx) continue;
        uint8_t i = d->pPixels[x];
        if (d->ucHasTransparency && i == d->ucTransparent) continue;   // keep what's underneath
        cv.set(c, r, RGB{pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]});
    }
}

bool open_file(const char* name) {
    gif.close();
    open_ok = false;
    String p = path(name);
    if (!gif.open(p.c_str(), f_open, f_close, f_read, f_seek, f_draw)) return false;
    canvas_w = gif.getCanvasWidth();
    canvas_h = gif.getCanvasHeight();
    if (canvas_w <= 0 || canvas_h <= 0 || canvas_w > 480) { gif.close(); return false; }
    strlcpy(cur, name, sizeof(cur));
    cv.clear();
    next_frame_ms = 0;
    open_ok = true;
    return true;
}

// Sorted names, so "next" is stable.
int names(char out[][28], int max) {
    int n = 0;
    Dir d = LittleFS.openDir("/gif");
    while (d.next() && n < max) {
        String f = d.fileName();
        if (!f.endsWith(".gif")) continue;
        f.remove(f.length() - 4);
        strlcpy(out[n++], f.c_str(), 28);
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && strcmp(out[j - 1], out[j]) > 0; j--) {
            char t[28]; memcpy(t, out[j], 28); memcpy(out[j], out[j - 1], 28); memcpy(out[j - 1], t, 28);
        }
    return n;
}

}  // namespace

void begin() {
    gif.begin(GIF_PALETTE_RGB888);
    LittleFS.mkdir("/gif");
    // The OTA loader applies an update at boot but never deletes the staged
    // image (~600 KB). We're running, so the update is done: reclaim the space.
    for (const char* f : {"firmware.bin", "/firmware.bin"})
        if (LittleFS.exists(f)) { LittleFS.remove(f); Serial.println("[gifs] removed leftover OTA image"); }
}

bool valid_name(const char* n) {
    size_t l = strlen(n);
    if (!l || l > 24) return false;
    for (const char* c = n; *c; c++)
        if (!(isalnum((unsigned char)*c) || *c == '-' || *c == '_')) return false;
    return true;
}

String path(const char* name) { return String("/gif/") + name + ".gif"; }

bool any() {
    static char tmp[1][28];
    return names(tmp, 1) > 0;
}

bool start(const char* name) {
    if (name && name[0]) return valid_name(name) && open_file(name);
    static char all[MAX_FILES][28];
    int n = names(all, MAX_FILES);
    if (!n) { stop(); return false; }
    int k = 0;
    for (int i = 0; i < n; i++) if (strcmp(all[i], cur) > 0) { k = i; break; }   // the one after the last played
    if (cur[0] && strcmp(all[n - 1], cur) <= 0) k = 0;
    for (int t = 0; t < n; t++, k = (k + 1) % n)
        if (open_file(all[k])) return true;
    return false;
}

void stop() { gif.close(); open_ok = false; }

void render(Canvas& out, uint32_t now) {
    if (open_ok && (int32_t)(now - next_frame_ms) >= 0) {
        int delay = 0;
        int r = gif.playFrame(false, &delay);
        if (r < 0) { open_ok = false; }
        else {
            if (r == 0) { gif.reset(); }          // looped: next playFrame starts over
            if (delay < 20) delay = 100;
            next_frame_ms = now + delay;
        }
    }
    out = cv;
}

const char* current() { return cur; }

void list(JsonArray out) {
    Dir d = LittleFS.openDir("/gif");
    while (d.next()) {
        String f = d.fileName();
        if (!f.endsWith(".gif")) continue;
        JsonObject o = out.add<JsonObject>();
        o["name"] = f.substring(0, f.length() - 4);
        o["size"] = d.fileSize();
    }
}

size_t budget_left() {
    FSInfo i;
    LittleFS.info(i);
    size_t free_b = i.totalBytes > i.usedBytes ? i.totalBytes - i.usedBytes : 0;
    return free_b > OTA_RESERVE ? free_b - OTA_RESERVE : 0;
}

bool remove(const char* name) {
    if (!valid_name(name)) return false;
    if (!strcmp(name, cur)) stop();
    return LittleFS.remove(path(name));
}

bool check(const char* name, int* w, int* h) {
    File f = LittleFS.open(path(name), "r");
    if (!f) return false;
    uint8_t hd[10];
    bool ok = f.read(hd, 10) == 10 && !memcmp(hd, "GIF8", 4);
    f.close();
    if (!ok) return false;
    *w = hd[6] | hd[7] << 8;
    *h = hd[8] | hd[9] << 8;
    return *w > 0 && *h > 0 && *w <= 480 && *h <= 480;
}

}  // namespace gifs
