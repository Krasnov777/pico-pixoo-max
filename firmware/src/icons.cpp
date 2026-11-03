#include "icons.h"
#include "icons_gen.h"
#include <string.h>

namespace icons {

const IconDef* find(const char* n) {
    if (!n || !n[0]) return nullptr;
    for (int i = 0; i < ICON_COUNT; i++)
        if (!strcmp(ICONS[i].name, n)) return &ICONS[i];
    return nullptr;
}

void draw(Canvas& c, const IconDef* ic, int x, int y, uint32_t ms) {
    if (!ic) return;
    int n = ic->size, f = (ms / ic->frame_ms) % ic->frames;
    const uint8_t* p = ic->data + f * n * n / 2;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            uint8_t b = p[(j * n + i) / 2];
            uint8_t v = (i & 1) ? (b & 15) : (b >> 4);
            if (v) c.set(x + i, y + j, RGB{ICON_PAL[v][0], ICON_PAL[v][1], ICON_PAL[v][2]});
        }
}

const IconDef* weather(const char* cond) {
    const IconDef* ic = find(cond);
    return ic ? ic : (cond && cond[0] ? find("exceptional") : nullptr);
}

const IconDef* mini(const char* cond) {
    struct { const char* k; const char* m; } map[] = {
        {"sunny", "m-sunny"}, {"clear-night", "m-night"}, {"partlycloudy", "m-partly"}, {"cloudy", "m-cloudy"},
        {"rainy", "m-rain"}, {"pouring", "m-rain"}, {"snowy", "m-snow"}, {"snowy-rainy", "m-snow"}, {"hail", "m-snow"},
        {"lightning", "m-storm"}, {"lightning-rainy", "m-storm"}, {"fog", "m-fog"}, {"windy", "m-wind"}, {"windy-variant", "m-wind"},
    };
    for (auto& e : map) if (cond && !strcmp(cond, e.k)) return find(e.m);
    return nullptr;
}

int count() { return ICON_COUNT; }
const char* name(int i) { return i >= 0 && i < ICON_COUNT ? ICONS[i].name : ""; }

bool is_notification(int i) {
    static const char* N[] = {"doorbell", "door-open", "door-closed"};
    for (auto n : N) if (!strcmp(ICONS[i].name, n)) return true;
    return false;
}

}  // namespace icons
