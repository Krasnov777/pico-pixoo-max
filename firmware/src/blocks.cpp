// BLOCKS: shapes of 1-4 cells, generated at random, fall into a 10x15 well of
// 2x2-pixel cells; full rows clear. The AI tries every rotation and column and
// scores the result (height, holes, bumpiness, rows cleared), then steers the
// shape there. After a random number of shapes it drops them anywhere and
// loses. Human: left/right move, up rotates, down drops.
#include "games.h"

#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <initializer_list>

namespace blocks {
namespace {

using namespace games;
using std::max;
using std::min;

constexpr int W = 10, H = 15;
constexpr uint32_t AI_MOVE_MS = 80, AI_FALL_MS = 260, HUMAN_FALL_MS = 650, HUMAN_MIN_MS = 180;
constexpr uint32_t CLEAR_MS = 300, IDLE_MS = 15000;

const RGB PAL[8] = {{0, 0, 0}, {255, 95, 95}, {255, 170, 60}, {255, 230, 80}, {90, 230, 110},
                    {80, 200, 255}, {130, 140, 255}, {235, 120, 255}};
const RGB WALL{60, 66, 90}, WALL_P1{40, 90, 160};

struct Shape { int8_t x[4], y[4]; uint8_t n, col, w, h; };

uint8_t well[H][W];
uint8_t tmp[H][W];
Shape cur, nxt;
int px = 0, py = 0;
enum Phase : uint8_t { PLAY, CLEAR, DEAD, OVER } phase = OVER;
bool full[H];
bool is_human = false, careless = false, started = false;
uint16_t points = 0, best_score = 0;
int pieces = 0, careless_after = 30;
int tx = 0, trot = 0;                 // AI target column / rotations still to do
uint32_t gt = 0, last_ms = 0, fall_at = 0, move_at = 0, phase_at = 0, last_input = 0;
uint32_t rng = 0xB10C5;

uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

void normalize(Shape& s) {
    int mx = 9, my = 9, Mx = -9, My = -9;
    for (int i = 0; i < s.n; i++) { mx = min(mx, (int)s.x[i]); my = min(my, (int)s.y[i]); Mx = max(Mx, (int)s.x[i]); My = max(My, (int)s.y[i]); }
    for (int i = 0; i < s.n; i++) { s.x[i] -= mx; s.y[i] -= my; }
    s.w = Mx - mx + 1; s.h = My - my + 1;
}

Shape make() {
    Shape s{};
    uint32_t r = rnd() % 100;
    s.n = r < 5 ? 1 : r < 15 ? 2 : r < 40 ? 3 : 4;      // mostly 4 cells, sometimes smaller
    s.x[0] = s.y[0] = 0;
    int have = 1;
    while (have < s.n) {
        int k = rnd() % have, d = rnd() % 4;
        int8_t x = s.x[k] + (d == 1) - (d == 3), y = s.y[k] + (d == 2) - (d == 0);
        bool dup = false;
        for (int i = 0; i < have; i++) dup |= s.x[i] == x && s.y[i] == y;
        if (!dup) { s.x[have] = x; s.y[have] = y; have++; }
    }
    s.col = 1 + rnd() % 7;
    normalize(s);
    return s;
}

Shape rotated(const Shape& s) {
    Shape r = s;
    for (int i = 0; i < s.n; i++) { r.x[i] = s.h - 1 - s.y[i]; r.y[i] = s.x[i]; }
    normalize(r);
    return r;
}

bool fits(const uint8_t (&b)[H][W], const Shape& s, int ox, int oy) {
    for (int i = 0; i < s.n; i++) {
        int x = ox + s.x[i], y = oy + s.y[i];
        if (x < 0 || x >= W || y >= H) return false;
        if (y >= 0 && b[y][x]) return false;
    }
    return true;
}

// How good is the well `b`? (higher = better)
long rate(const uint8_t (&b)[H][W], int lines) {
    int hgt[W], agg = 0, holes = 0, bump = 0;
    for (int x = 0; x < W; x++) {
        hgt[x] = 0;
        for (int y = 0; y < H; y++) if (b[y][x]) { hgt[x] = H - y; break; }
        agg += hgt[x];
        bool roof = false;
        for (int y = 0; y < H; y++) { if (b[y][x]) roof = true; else if (roof) holes++; }
    }
    for (int x = 0; x + 1 < W; x++) bump += abs(hgt[x] - hgt[x + 1]);
    return -51L * agg + 76L * lines - 100L * holes - 18L * bump;   // holes hurt most with odd shapes
}

int place(uint8_t (&b)[H][W], const Shape& s, int ox, int oy) {   // returns rows cleared
    for (int i = 0; i < s.n; i++) if (oy + s.y[i] >= 0) b[oy + s.y[i]][ox + s.x[i]] = s.col;
    int lines = 0;
    for (int y = 0; y < H; y++) {
        bool f = true;
        for (int x = 0; x < W; x++) f &= b[y][x] != 0;
        lines += f;
    }
    return lines;
}

void plan() {
    long best = -1000000000L;
    int bx = px, br = 0;
    Shape s = cur;
    for (int r = 0; r < 4; r++, s = rotated(s)) {
        for (int x = 0; x + s.w <= W; x++) {
            if (!fits(well, s, x, py)) continue;
            int y = py;
            while (fits(well, s, x, y + 1)) y++;
            memcpy(tmp, well, sizeof(tmp));
            int lines = place(tmp, s, x, y);
            long v = careless ? (long)(rnd() % 1000) : rate(tmp, lines);
            if (v > best) { best = v; bx = x; br = r; }
        }
    }
    tx = bx; trot = br;
}

void spawn() {
    cur = nxt;
    nxt = make();
    px = (W - cur.w) / 2;
    py = 0;
    if (!fits(well, cur, px, py)) { phase = DEAD; phase_at = gt; if (is_human && points > best_score) best_score = points; return; }
    pieces++;
    if (!is_human && pieces >= careless_after) careless = true;
    if (!is_human) plan();
    fall_at = gt;
}

void new_game(bool human_game) {
    memset(well, 0, sizeof(well));
    is_human = human_game;
    careless = false;
    points = 0;
    pieces = 0;
    careless_after = 25 + rnd() % 40;
    rng ^= millis();
    nxt = make();
    phase = PLAY;
    started = true;
    spawn();
}

void lock() {
    for (int i = 0; i < cur.n; i++)
        if (py + cur.y[i] < 0) { phase = DEAD; phase_at = gt; if (is_human && points > best_score) best_score = points; return; }
    int lines = place(well, cur, px, py);
    if (lines) {
        for (int y = 0; y < H; y++) { full[y] = true; for (int x = 0; x < W; x++) full[y] &= well[y][x] != 0; }
        static const uint8_t PTS[5] = {0, 1, 3, 5, 8};
        points += PTS[lines > 4 ? 4 : lines];
        phase = CLEAR;
        phase_at = gt;
        return;
    }
    spawn();
}

void collapse() {
    int dst = H - 1;
    for (int y = H - 1; y >= 0; y--)
        if (!full[y]) { if (dst != y) memcpy(well[dst], well[y], W); dst--; }
    for (; dst >= 0; dst--) memset(well[dst], 0, W);
}

uint32_t fall_ms() {
    if (!is_human) return AI_FALL_MS;
    uint32_t f = HUMAN_FALL_MS - points * 12;
    return f < HUMAN_MIN_MS ? HUMAN_MIN_MS : f;
}

void fall() {
    if (fits(well, cur, px, py + 1)) py++;
    else lock();
}

void update() {
    if (!started || (phase == OVER && !is_human && gt - phase_at > 3500)) { new_game(false); return; }
    switch (phase) {
        case PLAY:
            if (!is_human && gt - move_at >= AI_MOVE_MS) {        // steer towards the plan, then drop
                move_at = gt;
                if (trot > 0) {
                    Shape r = rotated(cur);
                    if (fits(well, r, px, py)) { cur = r; trot--; }
                    else if (fits(well, r, px - 1, py)) { cur = r; px--; trot--; }
                    else trot = 0;
                } else if (px < tx && fits(well, cur, px + 1, py)) px++;
                else if (px > tx && fits(well, cur, px - 1, py)) px--;
                else { fall(); fall_at = gt; }
            }
            if (phase == PLAY && gt - fall_at >= fall_ms()) { fall_at = gt; fall(); }
            break;
        case CLEAR:
            if (gt - phase_at >= CLEAR_MS) { collapse(); phase = PLAY; spawn(); }
            break;
        case DEAD:
            if (gt - phase_at >= H * 50 + 400) { phase = OVER; phase_at = gt; }
            break;
        case OVER:
            if (is_human && millis() - last_input > IDLE_MS && gt - phase_at > 3500) new_game(false);
            break;
    }
}

void cell(Canvas& c, int x, int y, RGB col) { c.fill(1 + 2 * x, 1 + 2 * y, 2, 2, col); }

}  // namespace

void draw(Canvas& c, uint32_t ms) {
    uint32_t d = ms - last_ms;
    last_ms = ms;
    gt += d > 100 ? 20 : d;                                     // paused while the screen is away
    update();
    if (phase == OVER) { games::game_over(c, gt - phase_at, points, is_human, best_score); return; }

    RGB wall = is_human ? WALL_P1 : WALL;
    for (int y = 0; y < 32; y++) { c.set(0, y, wall); c.set(21, y, wall); }
    for (int x = 0; x <= 21; x++) c.set(x, 31, wall);

    int grey_rows = phase == DEAD ? (int)((gt - phase_at) / 50) : 0;   // game over: greys out from the bottom
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (!well[y][x]) continue;
            RGB col = PAL[well[y][x]];
            if (phase == CLEAR && full[y]) col = ((gt - phase_at) / 75) % 2 ? RGB{255, 255, 255} : col;
            if (H - 1 - y < grey_rows) col = RGB{70, 70, 80};
            cell(c, x, y, col);
        }
    if (phase == PLAY) {
        if (is_human) {                                          // where it will land
            int gy = py;
            while (fits(well, cur, px, gy + 1)) gy++;
            for (int i = 0; i < cur.n; i++) cell(c, px + cur.x[i], gy + cur.y[i], scale(PAL[cur.col], 60));
        }
        for (int i = 0; i < cur.n; i++) cell(c, px + cur.x[i], py + cur.y[i], PAL[cur.col]);
    }
    // next shape (centred in an 8x8 box) and the score
    int ox = 23 + (8 - nxt.w * 2) / 2, oy = 2 + (8 - nxt.h * 2) / 2;
    for (int i = 0; i < nxt.n; i++) c.fill(ox + nxt.x[i] * 2, oy + nxt.y[i] * 2, 2, 2, PAL[nxt.col]);
    char s[6];
    snprintf(s, sizeof(s), "%u", points > 99 ? 99 : points);
    c.text(31 - Canvas::text_width(s), 13, s, col::WHITE);
    if (is_human) c.text(23, 25, "P1", RGB{80, 150, 255});
}

void input(Dir d) {
    last_input = millis();
    if (!is_human || phase == OVER) { new_game(true); return; }
    if (phase != PLAY) return;
    if (d == LEFT && fits(well, cur, px - 1, py)) px--;
    else if (d == RIGHT && fits(well, cur, px + 1, py)) px++;
    else if (d == UP) {
        Shape r = rotated(cur);
        for (int k : {0, -1, 1, -2})                              // nudge off walls if needed
            if (fits(well, r, px + k, py)) { cur = r; px += k; break; }
    } else if (d == DOWN) {
        while (fits(well, cur, px, py + 1)) py++;
        lock();
        fall_at = gt;
    }
}

bool human() { return is_human && millis() - last_input < IDLE_MS + 4000; }
void quit() { if (is_human) { is_human = false; phase = OVER; started = false; } }
uint16_t score() { return points; }
uint16_t best() { return best_score; }

}  // namespace blocks
