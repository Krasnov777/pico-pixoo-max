// SHOOTER: a ship at the bottom over a scrolling starfield; drones (wobble and
// shoot back), rocks (two hits) and fast zig-zaggers come down. The ship fires
// on its own. Waves get denser over time. Three lives.
// AI: dodge anything about to hit the ship, otherwise line up under the
// lowest enemy. After a while it gets sloppy at dodging, so games end.
// Human: left/right move the ship, up = rapid fire for 3 s, down = stop.
#include "games.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace shooter {
namespace {

using namespace games;

// Positions are in 1/16 pixel; the simulation runs in 20 ms ticks.
constexpr int TICK_MS = 20, SHIP_Y = 26, IDLE_MS = 15000;
constexpr int NE = 10, NS = 10, NB = 8, NP = 40, NSTAR = 18;

struct Star  { int16_t x, y; uint8_t v; };
struct Enemy { bool on; uint8_t type, hp, flash; int16_t x, y, vx, vy, base; uint16_t age, fire_in; };
struct Shot  { bool on; int16_t x, y, vy; };
struct Part  { bool on; int16_t x, y, vx, vy; uint8_t life, max; RGB c; };

Star stars[NSTAR];
Enemy en[NE];
Shot ps[NS], es[NB];
Part pt[NP];
int ship_x = 16 * 16, target_x = 16 * 16;
int lives = 3, invuln = 0, fire_cd = 0, rapid = 0, spawn_cd = 60, spawn_every = 70;
uint32_t ticks = 0, sloppy_at = 0;
enum Phase : uint8_t { PLAY, DEAD, OVER } phase = OVER;
bool is_human = false, started = false;
uint16_t points = 0, best_score = 0;
uint32_t gt = 0, last_ms = 0, sim_t = 0, phase_at = 0, last_input = 0;
uint32_t rng = 0x5407E2;

const RGB SHIP{230, 240, 255}, COCKPIT{90, 220, 255}, SHOT{255, 230, 90}, ESHOT{255, 70, 70};
const RGB DRONE{235, 110, 255}, ROCK{170, 160, 150}, ZIG{255, 120, 60};

uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
int rr(int a, int b) { return a + (int)(rnd() % (uint32_t)(b - a + 1)); }

void boom(int x, int y, RGB c, int n) {
    for (int i = 0, k = 0; i < NP && k < n; i++) {
        if (pt[i].on) continue;
        float a = (k * 6.2832f) / n + (rnd() % 100) / 100.0f;
        int sp = rr(6, 18);
        pt[i] = {true, (int16_t)x, (int16_t)y, (int16_t)(cosf(a) * sp), (int16_t)(sinf(a) * sp), 0, (uint8_t)rr(12, 22),
                 k % 3 == 0 ? RGB{255, 230, 120} : c};
        k++;
    }
}

void enemy_size(const Enemy& e, int& w, int& h) { w = e.type == 1 ? 4 : 3; h = e.type == 2 ? 2 : e.type == 1 ? 4 : 3; }

bool hits(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

void new_game(bool human_game) {
    memset(en, 0, sizeof(en)); memset(ps, 0, sizeof(ps)); memset(es, 0, sizeof(es)); memset(pt, 0, sizeof(pt));
    for (auto& s : stars) s = {(int16_t)rr(0, 31), (int16_t)(rr(0, 31) * 16), (uint8_t)rr(3, 14)};
    ship_x = target_x = 16 * 16;
    lives = 3; invuln = 60; fire_cd = 0; rapid = 0; spawn_cd = 50; spawn_every = 70;
    points = 0; ticks = 0;
    is_human = human_game;
    rng ^= millis();
    sloppy_at = 1500 + rnd() % 4000;              // the AI stops dodging well after 30..110 s
    phase = PLAY;
    started = true;
}

void ship_hit() {
    boom(ship_x, SHIP_Y * 16 + 32, SHIP, 16);
    lives--;
    invuln = 90;
    if (lives <= 0) {
        boom(ship_x, SHIP_Y * 16 + 32, COCKPIT, 20);
        phase = DEAD;
        phase_at = gt;
        if (is_human && points > best_score) best_score = points;
    }
}

void ai() {
    int sx = ship_x / 16;
    bool careful = ticks < sloppy_at || rnd() % 3 == 0;
    // Danger: something in the ship's columns that reaches it soon.
    int danger = 0;
    for (auto& b : es) if (b.on && abs(b.x - sx) <= 3 && b.y / 16 > 12) danger += b.x <= sx ? 1 : -1;
    for (auto& e : en) {
        if (!e.on) continue;
        int w, h; enemy_size(e, w, h);
        int ex = e.x / 16;
        if (e.y / 16 + h > 15 && ex - 2 <= sx + 2 && ex + w + 1 >= sx - 2) danger += ex + w / 2 <= sx ? 1 : -1;
    }
    if (danger && careful) {
        int dir = danger > 0 ? 1 : -1;                          // threat on the left: go right
        if ((dir > 0 && sx > 26) || (dir < 0 && sx < 5)) dir = -dir;
        target_x = (sx + dir * 7) * 16;
    } else {
        int best = -1, by = -100;
        for (int i = 0; i < NE; i++) if (en[i].on && en[i].y > by && en[i].y / 16 < 20) { by = en[i].y; best = i; }
        if (best >= 0) { int w, h; enemy_size(en[best], w, h); target_x = (en[best].x / 16 + w / 2) * 16; }
    }
}

void tick() {
    ticks++;
    for (auto& s : stars) { s.y += s.v; if (s.y >= 32 * 16) { s.y -= 32 * 16; s.x = rr(0, 31); } }
    for (auto& p : pt) if (p.on) { p.x += p.vx; p.y += p.vy; if (++p.life >= p.max) p.on = false; }
    if (phase != PLAY) return;

    if (!is_human) ai();
    if (target_x < 2 * 16) target_x = 2 * 16;
    if (target_x > 29 * 16) target_x = 29 * 16;
    int dx = target_x - ship_x;
    ship_x += dx > 14 ? 14 : dx < -14 ? -14 : dx;                 // ~45 px/s
    if (invuln) invuln--;
    if (rapid) rapid--;

    if (--fire_cd <= 0) {
        fire_cd = rapid ? 5 : 12;
        for (auto& s : ps) if (!s.on) { s = {true, (int16_t)(ship_x / 16), (int16_t)((SHIP_Y - 1) * 16), -40}; break; }
    }
    for (auto& s : ps) if (s.on) { s.y += s.vy; if (s.y < -32) s.on = false; }
    for (auto& b : es) if (b.on) { b.y += b.vy; if (b.y > 32 * 16) b.on = false; }

    // waves: more and faster over time
    if (--spawn_cd <= 0) {
        if (ticks % 100 == 0 && spawn_every > 18) spawn_every -= 3;
        spawn_cd = spawn_every + rr(-10, 10);
        for (auto& e : en) if (!e.on) {
            int t = rnd() % 10;
            uint8_t type = t < 5 ? 0 : t < 8 ? 1 : 2;
            int speed = 6 + (int)(ticks / 900);
            e = {true, type, (uint8_t)(type == 1 ? 2 : 1), 0, (int16_t)(rr(2, 27) * 16), (int16_t)(-4 * 16), 0,
                 (int16_t)(type == 2 ? speed + 8 : type == 1 ? speed + rr(0, 3) : speed), 0, 0, (uint16_t)rr(40, 120)};
            if (type == 2) e.vx = rnd() % 2 ? 12 : -12;
            e.base = e.x;
            break;
        }
    }
    for (auto& e : en) {
        if (!e.on) continue;
        e.age++;
        if (e.flash) e.flash--;
        e.y += e.vy;
        if (e.type == 0) e.x = e.base + (int16_t)(sinf(e.age / 14.0f) * 48);      // drones wobble
        if (e.type == 2) { e.x += e.vx; if (e.x < 16 || e.x > 28 * 16) e.vx = -e.vx; }
        if (e.type == 0 && e.y > 0 && --e.fire_in == 0) {
            e.fire_in = rr(70, 150);
            for (auto& b : es) if (!b.on) { b = {true, (int16_t)(e.x / 16 + 1), (int16_t)(e.y + 48), 22}; break; }
        }
        if (e.y > 33 * 16) e.on = false;
    }
    // collisions
    for (auto& s : ps) {
        if (!s.on) continue;
        for (auto& e : en) {
            if (!e.on) continue;
            int w, h; enemy_size(e, w, h);
            if (hits(s.x, s.y / 16, 1, 2, e.x / 16, e.y / 16, w, h)) {
                s.on = false;
                e.flash = 3;
                if (--e.hp == 0) {
                    e.on = false;
                    boom(e.x + w * 8, e.y + h * 8, e.type == 0 ? DRONE : e.type == 1 ? ROCK : ZIG, 9);
                    points += e.type + 1;
                }
                break;
            }
        }
    }
    if (!invuln) {
        int sx = ship_x / 16 - 2;
        for (auto& e : en) {
            int w, h; enemy_size(e, w, h);
            if (e.on && hits(sx, SHIP_Y, 5, 4, e.x / 16, e.y / 16, w, h)) { e.on = false; boom(e.x + 24, e.y + 24, ZIG, 8); ship_hit(); break; }
        }
        for (auto& b : es)
            if (!invuln && b.on && hits(sx, SHIP_Y + 1, 5, 3, b.x, b.y / 16, 1, 2)) { b.on = false; ship_hit(); }
    }
}

void draw_ship(Canvas& c, int cx, uint32_t t) {
    static const char* const SH[4] = {"..#..", ".###.", "##c##", "#.#.#"};
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 5; i++)
            if (SH[j][i] != '.') c.set(cx - 2 + i, SHIP_Y + j, SH[j][i] == 'c' ? COCKPIT : SHIP);
    RGB flame = (t / 60) % 2 ? RGB{255, 150, 40} : RGB{255, 220, 90};       // engine flicker
    c.set(cx, SHIP_Y + 4, flame);
    if ((t / 90) % 2) c.set(cx, SHIP_Y + 5, scale(flame, 140));
}

}  // namespace

void draw(Canvas& c, uint32_t ms) {
    uint32_t d = ms - last_ms;
    last_ms = ms;
    gt += d > 100 ? TICK_MS : d;                                  // paused while the screen is away
    if (!started || (phase == OVER && !is_human && gt - phase_at > 3500)) new_game(false);
    if (phase == OVER && is_human && millis() - last_input > IDLE_MS && gt - phase_at > 3500) new_game(false);
    while (gt - sim_t >= TICK_MS) { sim_t += TICK_MS; tick(); }
    if (gt - sim_t > 200) sim_t = gt;
    if (phase == DEAD && gt - phase_at > 1500) { phase = OVER; phase_at = gt; }

    if (phase == OVER) { games::game_over(c, gt - phase_at, points, is_human, best_score); return; }
    for (auto& s : stars) c.set(s.x, s.y / 16, scale(RGB{200, 210, 255}, 40 + s.v * 12));
    for (auto& e : en) {
        if (!e.on) continue;
        int x = e.x / 16, y = e.y / 16;
        RGB col = e.flash ? RGB{255, 255, 255} : e.type == 0 ? DRONE : e.type == 1 ? ROCK : ZIG;
        if (e.type == 0) {                                        // drone: a little saucer with a blinking eye
            c.set(x + 1, y, col); c.fill(x, y + 1, 3, 1, col); c.set(x, y + 2, col); c.set(x + 2, y + 2, col);
            if ((e.age / 8) % 2) c.set(x + 1, y + 1, RGB{255, 255, 120});
        } else if (e.type == 1) {                                 // rock
            c.fill(x + 1, y, 2, 4, col); c.fill(x, y + 1, 4, 2, col);
            c.set(x + 1 + (e.age / 10) % 2, y + 1, scale(col, 150));
        } else {                                                  // zig-zagger
            c.fill(x, y, 3, 1, col); c.set(x + 1, y + 1, col);
        }
    }
    for (auto& s : ps) if (s.on) { c.set(s.x, s.y / 16, SHOT); c.set(s.x, s.y / 16 + 1, scale(SHOT, 120)); }
    for (auto& b : es) if (b.on) c.set(b.x, b.y / 16, ESHOT);
    for (auto& p : pt) if (p.on) c.set(p.x / 16, p.y / 16, scale(p.c, 256 - p.life * 256 / p.max));
    if (phase == PLAY && !(invuln && (gt / 100) % 2)) draw_ship(c, ship_x / 16, gt);
    char s[8];
    snprintf(s, sizeof(s), "%u", points);
    c.text(1, 1, s, scale(col::WHITE, 150));
    for (int i = 0; i < lives; i++) c.set(30 - i * 2, 1, is_human ? RGB{80, 150, 255} : RGB{255, 80, 80});
}

void input(Dir d) {
    last_input = millis();
    if (!is_human || phase == OVER) { new_game(true); return; }
    if (phase != PLAY) return;
    if (d == LEFT) target_x -= 5 * 16;
    else if (d == RIGHT) target_x += 5 * 16;
    else if (d == UP) rapid = 150;
    else target_x = ship_x;
}

bool human() { return is_human && millis() - last_input < IDLE_MS + 4000; }
void quit() { if (is_human) { is_human = false; started = false; } }
uint16_t score() { return points; }
uint16_t best() { return best_score; }

}  // namespace shooter
