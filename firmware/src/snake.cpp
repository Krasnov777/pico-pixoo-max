// SNAKE: a snake game on a 15x15 board of 2x2-pixel cells, drawn in half-cell
// steps. The AI takes the shortest path to the apple as long as it can still
// reach its own tail afterwards; after a random number of apples it gets
// careless and crashes. Human: the arrows steer.
#include "games.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace snake {
using games::Dir;
using games::UP;
using games::RIGHT;
using games::DOWN;
using games::LEFT;
namespace {

constexpr int N = 15, CELLS = N * N;
constexpr uint32_t AI_STEP_MS = 110, HUMAN_STEP_MS = 190, HUMAN_MIN_MS = 110;
constexpr uint32_t IDLE_MS = 15000;        // human gone this long after a game: the AI plays again

const RGB BORDER{28, 70, 44}, BORDER_P1{40, 90, 160}, HEAD{215, 255, 215}, HEAD_P1{150, 225, 255};
const RGB BODY{70, 230, 100}, TAIL{20, 85, 40}, APPLE{255, 110, 90}, SPARK{255, 220, 60};

enum Phase : uint8_t { PLAY, CRASH, OVER };

// The body is a ring buffer of cell indices (y * N + x), head at body[head_i].
uint8_t body[CELLS];
bool occ[CELLS];
int head_i = 0, len = 0;
int apple = -1;
Dir dir = RIGHT;
Phase phase = OVER;
bool is_human = false, careless = false;
uint16_t points = 0, best_score = 0;
int target = 20;                            // apples before the AI gets careless
int since_apple = 0;                        // AI steps since the last apple (loop breaker)
uint32_t last_step = 0, phase_at = 0, last_input = 0, eaten_at = 0;
int planned = -1;                           // the next head cell, drawn half-way for smooth motion
bool have_plan = false;                     // AI: `planned` is its next move (state is fixed between steps)
Dir queue[2];
int queued = 0;
uint32_t rng = 0x5EED1234;

// BFS scratch (static: no stack use)
int16_t prev_[CELLS];
uint8_t q_[CELLS];
bool blk[CELLS];
uint8_t path_[CELLS];
uint8_t sim[CELLS + 1];

uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

int seg(int k) { return body[(head_i - k + CELLS) % CELLS]; }
int cx(int c) { return c % N; }
int cy(int c) { return c / N; }

int step_to(int c, Dir d) {
    int x = cx(c) + (d == RIGHT) - (d == LEFT), y = cy(c) + (d == DOWN) - (d == UP);
    return (x < 0 || y < 0 || x >= N || y >= N) ? -1 : y * N + x;
}

// Shortest path from a to b avoiding blk[] (b itself may be blocked). Fills
// path_[0..n-1] (first step first) and returns n, or -1.
int bfs(int a, int b) {
    for (int i = 0; i < CELLS; i++) prev_[i] = -1;
    int qh = 0, qt = 0;
    q_[qt++] = a;
    prev_[a] = a;
    while (qh < qt) {
        int p = q_[qh++];
        if (p == b) {
            int n = 0;
            for (int c = b; c != a; c = prev_[c]) n++;
            int i = n;
            for (int c = b; c != a; c = prev_[c]) path_[--i] = c;
            return n;
        }
        for (int d = 0; d < 4; d++) {
            int nb = step_to(p, (Dir)d);
            if (nb >= 0 && prev_[nb] < 0 && (!blk[nb] || nb == b)) { prev_[nb] = p; q_[qt++] = nb; }
        }
    }
    return -1;
}

// Can the head still reach the tail if the snake is `cells[0..n-1]` (head first)?
bool tail_reachable(const uint8_t* cells, int n) {
    memset(blk, 0, sizeof(blk));
    for (int i = 1; i < n - 1; i++) blk[cells[i]] = true;
    return bfs(cells[0], cells[n - 1]) >= 0;
}

void block_body() {
    memset(blk, 0, sizeof(blk));
    for (int k = 0; k < len - 1; k++) blk[seg(k)] = true;   // the tail moves away
}

int ai_move() {
    if (careless) return step_to(seg(0), dir);              // straight on until it hits something
    block_body();
    int n = apple >= 0 ? bfs(seg(0), apple) : -1;
    // Chasing its own tail can settle into a cycle where the apple never becomes
    // safe, and the game would never end (seen after ~450 games). After a few laps
    // without an apple, go for it anyway, or give up and crash if it can't.
    if (since_apple > 2 * len + 60) {
        if (n > 0) return path_[0];
        careless = true;
        return step_to(seg(0), dir);
    }
    if (n > 0) {
        // The snake after eating: the path reversed, then the old body (one longer).
        int m = 0;
        for (int i = n - 1; i >= 0 && m < len + 1; i--) sim[m++] = path_[i];
        for (int k = 0; m < len + 1; k++) sim[m++] = seg(k);
        int first = path_[0];
        if (tail_reachable(sim, m)) return first;
    }
    // No safe way to the apple: follow the tail the long way round.
    int best = -1, best_d = -1;
    for (int d = 0; d < 4; d++) {
        int c = step_to(seg(0), (Dir)d);
        if (c < 0) continue;
        block_body();
        if (blk[c]) continue;
        int m = 0;
        sim[m++] = c;
        for (int k = 0; k < len - 1; k++) sim[m++] = seg(k);
        if (!tail_reachable(sim, m)) continue;
        int dd = apple >= 0 ? abs(cx(c) - cx(apple)) + abs(cy(c) - cy(apple)) : 0;
        if (dd > best_d) { best = c; best_d = dd; }
    }
    return best;
}

Dir dir_of(int from, int to) {
    if (to == from - N) return UP;
    if (to == from + 1) return RIGHT;
    if (to == from + N) return DOWN;
    return LEFT;
}

void place_apple() {
    int free_n = CELLS - len;
    if (free_n <= 0) { apple = -1; return; }
    int k = rnd() % free_n;
    for (int c = 0; c < CELLS; c++)
        if (!occ[c] && k-- == 0) { apple = c; return; }
}

void new_game(bool human_game, uint32_t ms) {
    memset(occ, 0, sizeof(occ));
    len = 3; head_i = 2;
    body[0] = 7 * N + 3; body[1] = 7 * N + 4; body[2] = 7 * N + 5;   // tail .. head, moving right
    for (int i = 0; i < 3; i++) occ[body[i]] = true;
    dir = RIGHT;
    points = 0;
    since_apple = 0;
    careless = false;
    is_human = human_game;
    target = 12 + rnd() % 25;
    queued = 0;
    rng ^= ms;
    place_apple();
    phase = PLAY;
    phase_at = last_step = ms;
    planned = -1;
    have_plan = false;
}

uint32_t step_ms() {
    if (!is_human) return AI_STEP_MS;
    uint32_t s = HUMAN_STEP_MS - points * 4;
    return s < HUMAN_MIN_MS ? HUMAN_MIN_MS : s;
}

Dir human_dir() {
    while (queued) {                                          // next queued turn that isn't a U-turn
        Dir d = queue[0];
        queue[0] = queue[1];
        queued--;
        if ((d + 2) % 4 != dir) return d;
    }
    return dir;
}

void game_over(uint32_t ms) {
    phase = CRASH;
    phase_at = ms;
    if (is_human && points > best_score) best_score = points;
}

void step(uint32_t ms) {
    int next;
    if (is_human) { dir = human_dir(); next = step_to(seg(0), dir); }
    else {
        next = have_plan ? planned : ai_move();
        if (next >= 0) dir = dir_of(seg(0), next);
    }
    bool grows = next >= 0 && next == apple;
    int tail = seg(len - 1);
    if (next < 0 || (occ[next] && (grows || next != tail))) { game_over(ms); return; }
    if (!grows) { occ[tail] = false; }
    head_i = (head_i + 1) % CELLS;
    body[head_i] = next;
    occ[next] = true;
    since_apple = grows ? 0 : since_apple + 1;
    if (grows) {
        len++;
        points++;
        eaten_at = ms;
        if (!is_human && points >= target) careless = true;
        place_apple();
        if (apple < 0) { game_over(ms); return; }         // the board is full: a win, of sorts
    }
    // Where the head goes next: the AI's actual next move, a guess for humans.
    if (is_human) { planned = step_to(seg(0), queued ? queue[0] : dir); have_plan = false; }
    else { planned = ai_move(); have_plan = true; }
}

void update(uint32_t ms) {
    if (phase == OVER && len == 0 && !is_human) { new_game(false, ms); return; }
    if (ms - last_step > 1000 && phase == PLAY) last_step = ms;   // screen was off: don't catch up
    switch (phase) {
        case PLAY:
            while (ms - last_step >= step_ms() && phase == PLAY) { last_step += step_ms(); step(ms); }
            break;
        case CRASH:
            if (ms - phase_at > 600) {                            // crumble from the tail
                int gone = (ms - phase_at - 600) / 45 * 2;
                if (gone >= len) { phase = OVER; phase_at = ms; }
            }
            break;
        case OVER:
            if (!is_human && ms - phase_at > 3500) new_game(false, ms);
            else if (is_human && ms - last_input > IDLE_MS && ms - phase_at > 3500) new_game(false, ms);
            break;
    }
}

void cell(Canvas& c, int i, RGB col) { c.fill(1 + 2 * cx(i), 1 + 2 * cy(i), 2, 2, col); }

// The half of cell `to` nearest to `from` (1 px of motion).
void half(Canvas& c, int from, int to, RGB col) {
    int x = 1 + 2 * cx(to), y = 1 + 2 * cy(to);
    Dir d = dir_of(from, to);
    if (d == RIGHT) c.fill(x, y, 1, 2, col);
    else if (d == LEFT) c.fill(x + 1, y, 1, 2, col);
    else if (d == DOWN) c.fill(x, y, 2, 1, col);
    else c.fill(x, y + 1, 2, 1, col);
}

}  // namespace

void draw(Canvas& c, uint32_t ms) {
    update(ms);
    RGB edge = is_human ? BORDER_P1 : BORDER;
    for (int i = 0; i < Canvas::W; i++) { c.set(i, 0, edge); c.set(i, 31, edge); c.set(0, i, edge); c.set(31, i, edge); }

    if (phase == OVER) { games::game_over(c, ms - phase_at, points, is_human, best_score); return; }

    int shown = len;
    RGB flash{};
    bool flashing = false;
    if (phase == CRASH) {
        uint32_t t = ms - phase_at;
        if (t < 600) { flashing = true; flash = (t / 100) % 2 ? RGB{255, 255, 255} : RGB{255, 60, 60}; }
        else { shown = len - (int)((t - 600) / 45) * 2; flashing = true; flash = RGB{150, 40, 40}; }
    }
    uint32_t sp = step_ms();
    bool half_step = phase == PLAY && ms - last_step >= sp / 2;

    // apple, pulsing
    if (apple >= 0 && phase == PLAY) {
        int k = 190 + (int)(66 * sinf(ms / 160.0f));            // bright enough to stand out in phosphor themes
        cell(c, apple, scale(APPLE, k));
    }
    // body, tail first so the head is on top; the tail end retracts half a cell mid-step
    for (int k = shown - 1; k >= 0; k--) {
        RGB col = flashing ? flash : k == 0 ? (is_human ? HEAD_P1 : HEAD)
                : mix(BODY, TAIL, ((k - 1) * 4 / (len > 2 ? len - 2 : 1)) * 64);
        if (k == len - 1 && half_step && len > 1) half(c, seg(k - 1), seg(k), col);
        else cell(c, seg(k), col);
    }
    if (half_step && planned >= 0 && !occ[planned] && !flashing) half(c, seg(0), planned, is_human ? HEAD_P1 : HEAD);
    // sparkle when an apple is eaten
    if (phase == PLAY && ms - eaten_at < 200) {
        int x = 1 + 2 * cx(seg(0)), y = 1 + 2 * cy(seg(0));
        c.set(x - 1, y - 1, SPARK); c.set(x + 2, y - 1, SPARK); c.set(x - 1, y + 2, SPARK); c.set(x + 2, y + 2, SPARK);
    }
}

void input(Dir d) {
    uint32_t ms = millis();
    last_input = ms;
    if (!is_human || phase != PLAY) {                     // take over: a fresh game for the human
        if (phase == PLAY || ms - phase_at > 600) { new_game(true, ms); if ((d + 2) % 4 != RIGHT) dir = d; }
        return;
    }
    if (queued < 2) queue[queued++] = d;
}

bool human() { return is_human && millis() - last_input < IDLE_MS + 4000; }
void quit() { if (is_human) { is_human = false; phase = OVER; len = 0; } }
uint16_t score() { return points; }
uint16_t best() { return best_score; }

}  // namespace snake
