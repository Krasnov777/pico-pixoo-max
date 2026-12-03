// MAZE: a first-person maze drawn with a raycaster, like the early-90s 3D
// shooters, but without shooting. Every level is a new random maze with gold
// gems in some dead ends and a green exit door in the dead end furthest from
// the start. Find the exit before the time bar at the top runs out. A gem
// scores 1 and an exit 5. Mazes grow with the level.
// The movement is grid-based (one corridor cell per step, 90-degree turns),
// so the web page arrows map onto it cleanly.
// AI: the right-hand rule, which always finds the exit in a maze without
// loops. After 1-3 levels it gets lost (random turns) and the clock runs
// out, so games end.
// Human: up = step forward, left/right = turn, down = turn around.
#include "games.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace maze {
namespace {

using namespace games;

constexpr int MAXN = 10, MAXM = 2 * MAXN + 1;              // maze cells per side / map tiles per side
constexpr uint32_t IDLE_MS = 15000, INTRO_MS = 1600, WIN_MS = 900, TIMEUP_MS = 1400;
constexpr uint32_t AI_MOVE_MS = 240, AI_TURN_MS = 200, HUMAN_MOVE_MS = 200, HUMAN_TURN_MS = 160;
constexpr int MAX_GEMS = 5;
constexpr float FOV = 0.70f;                                // camera plane length (~70 degrees)

enum Tile : uint8_t { FLOOR, STONE, BLUE, MOSS, EXIT };
enum Phase : uint8_t { INTRO, PLAY, WIN, TIMEUP, OVER };
enum Act : uint8_t { NONE, MOVE, TURN, BUMP };

uint8_t map_[MAXM][MAXM];
int m = 13;                                                  // map size this level (2n+1)
int px = 1, py = 1, heading = 1;                             // player tile and heading (UP/RIGHT/DOWN/LEFT)
int exit_x = 0, exit_y = 0;                                  // the tile in front of the exit door
int gem_x[MAX_GEMS], gem_y[MAX_GEMS], gems = 0;
bool gem_on[MAX_GEMS];

struct Action { Act a; int8_t turn; uint32_t at, dur; };
Action act{NONE, 0, 0, 0};
bool then_move = false;                                      // AI: step forward after this turn
Dir queue[2];
int queued = 0;

Phase phase = OVER;
bool is_human = false, started = false, lost = false;
int level = 1, lost_after = 3;
uint16_t points = 0, best_score = 0;
uint32_t gt = 0, last_ms = 0, phase_at = 0, last_input = 0, level_ms = 0, play_ms = 0, flash_at = 0;
uint32_t rng = 0x3A2E01;
float zbuf[Canvas::W];

uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};

bool open_at(int x, int y) { return x > 0 && y > 0 && x < m - 1 && y < m - 1 && map_[y][x] == FLOOR; }
bool open_dir(int h) { return open_at(px + DX[h], py + DY[h]); }
int open_count(int x, int y) { int n = 0; for (int h = 0; h < 4; h++) n += open_at(x + DX[h], y + DY[h]); return n; }

// Recursive backtracker on an n x n grid of cells (odd tiles), explicit stack.
void carve(int n) {
    static uint8_t stack[MAXN * MAXN];
    m = 2 * n + 1;
    for (int y = 0; y < m; y++)
        for (int x = 0; x < m; x++) {
            uint32_t r = rnd() % 10;
            map_[y][x] = r < 7 ? STONE : r < 9 ? BLUE : MOSS;
        }
    int sp = 0;
    stack[sp++] = 0;
    map_[1][1] = FLOOR;
    while (sp) {
        int c = stack[sp - 1], cx = c % n, cy = c / n;
        int dirs[4], nd = 0;
        for (int h = 0; h < 4; h++) {
            int nx = cx + DX[h], ny = cy + DY[h];
            if (nx >= 0 && ny >= 0 && nx < n && ny < n && map_[2 * ny + 1][2 * nx + 1] != FLOOR) dirs[nd++] = h;
        }
        if (!nd) { sp--; continue; }
        int h = dirs[rnd() % nd], nx = cx + DX[h], ny = cy + DY[h];
        map_[2 * cy + 1 + DY[h]][2 * cx + 1 + DX[h]] = FLOOR;
        map_[2 * ny + 1][2 * nx + 1] = FLOOR;
        stack[sp++] = ny * n + nx;
    }
}

// Distances from the start (BFS over tiles) to find the dead end furthest away.
void place_exit_and_gems() {
    static int16_t dist[MAXM * MAXM];
    static uint16_t q[MAXM * MAXM];
    for (int i = 0; i < m * m; i++) dist[i] = -1;
    int qh = 0, qt = 0;
    q[qt++] = 1 * m + 1;
    dist[1 * m + 1] = 0;
    while (qh < qt) {
        int t = q[qh++], x = t % m, y = t / m;
        for (int h = 0; h < 4; h++) {
            int nx = x + DX[h], ny = y + DY[h];
            if (open_at(nx, ny) && dist[ny * m + nx] < 0) { dist[ny * m + nx] = dist[t] + 1; q[qt++] = ny * m + nx; }
        }
    }
    // dead ends (cells with one way out), furthest first for the exit
    static uint16_t ends[MAXN * MAXN];
    int ne = 0, far = -1, far_d = -1;
    for (int y = 1; y < m; y += 2)
        for (int x = 1; x < m; x += 2)
            if ((x != 1 || y != 1) && open_count(x, y) == 1) {
                ends[ne++] = y * m + x;
                if (dist[y * m + x] > far_d) { far_d = dist[y * m + x]; far = ne - 1; }
            }
    if (far < 0) { ends[0] = (m - 2) * m + (m - 2); ne = 1; far = 0; }   // can't happen in a real maze
    exit_x = ends[far] % m; exit_y = ends[far] / m;
    for (int h = 0; h < 4; h++)                                  // the wall facing the way in is the door
        if (open_at(exit_x - DX[h], exit_y - DY[h])) { map_[exit_y + DY[h]][exit_x + DX[h]] = EXIT; break; }
    ends[far] = ends[--ne];
    gems = 0;
    while (ne && gems < MAX_GEMS && gems < 2 + level / 2) {
        int k = rnd() % ne;
        gem_x[gems] = ends[k] % m; gem_y[gems] = ends[k] / m; gem_on[gems] = true; gems++;
        ends[k] = ends[--ne];
    }
}

void new_level(uint32_t t) {
    int n = 5 + level;                                          // 6x6 cells on level 1, up to 10x10
    if (n > MAXN) n = MAXN;
    carve(n);
    place_exit_and_gems();
    px = py = 1;
    heading = open_dir(RIGHT) ? RIGHT : DOWN;
    act = {NONE, 0, 0, 0};
    then_move = false;
    queued = 0;
    // About one second per corridor tile, a little more for humans.
    level_ms = (uint32_t)(n * n) * (is_human ? 1300 : 1000) + 12000;
    play_ms = 0;
    phase = INTRO;
    phase_at = t;
}

void new_game(bool human_game) {
    is_human = human_game;
    started = true;
    lost = false;
    level = 1;
    lost_after = 1 + rnd() % 3;                                 // the AI gets lost after 1-3 levels
    points = 0;
    rng ^= millis();
    new_level(gt);
}

void start(Act a, int turn, uint32_t dur) { act = {a, (int8_t)turn, gt, dur}; }

// The AI picks its next action when the previous one is done.
void ai_next() {
    if (then_move) { then_move = false; if (open_dir(heading)) { start(MOVE, 0, AI_MOVE_MS); return; } }
    int r = (heading + 1) % 4, l = (heading + 3) % 4;
    if (lost) {                                                 // wander: any way but back, unless stuck
        int opts[3], n = 0;
        if (open_dir(heading)) opts[n++] = 0;
        if (open_dir(r)) opts[n++] = 1;
        if (open_dir(l)) opts[n++] = -1;
        if (!n) { start(TURN, 2, AI_TURN_MS * 2); then_move = true; return; }
        int k = opts[rnd() % n];
        if (k == 0) start(MOVE, 0, AI_MOVE_MS);
        else { start(TURN, k, AI_TURN_MS); then_move = true; }
        return;
    }
    if (open_dir(r)) { start(TURN, 1, AI_TURN_MS); then_move = true; }
    else if (open_dir(heading)) start(MOVE, 0, AI_MOVE_MS);
    else if (open_dir(l)) { start(TURN, -1, AI_TURN_MS); then_move = true; }
    else { start(TURN, 2, AI_TURN_MS * 2); then_move = true; }
}

void human_next() {
    if (!queued) return;
    Dir d = queue[0];
    queue[0] = queue[1];
    queued--;
    if (d == UP) { if (open_dir(heading)) start(MOVE, 0, HUMAN_MOVE_MS); else start(BUMP, 0, 220); }
    else if (d == RIGHT) start(TURN, 1, HUMAN_TURN_MS);
    else if (d == LEFT) start(TURN, -1, HUMAN_TURN_MS);
    else start(TURN, 2, HUMAN_TURN_MS * 2);
}

void finish_action() {
    if (act.a == MOVE) {
        px += DX[heading]; py += DY[heading];
        for (int i = 0; i < gems; i++)
            if (gem_on[i] && gem_x[i] == px && gem_y[i] == py) { gem_on[i] = false; points++; flash_at = gt; }
        if (px == exit_x && py == exit_y) {
            points += 5;
            if (!is_human && level >= lost_after) lost = true;
            phase = WIN; phase_at = gt;
        }
    } else if (act.a == TURN) heading = (heading + act.turn + 4) % 4;
    act.a = NONE;
}

void update() {
    switch (phase) {
        case INTRO:
            if (gt - phase_at >= INTRO_MS) { phase = PLAY; phase_at = gt; }
            break;
        case PLAY: {
            uint32_t from = phase_at;
            play_ms = gt - from;
            for (int guard = 0; guard < 8; guard++) {                // catch up on actions that are done
                if (act.a != NONE && gt - act.at >= act.dur) { uint32_t end = act.at + act.dur; finish_action(); act.at = end; }
                if (phase != PLAY) break;
                if (act.a == NONE) {
                    uint32_t keep = act.at;
                    if (is_human) human_next(); else ai_next();
                    if (act.a != NONE && keep && gt - keep < 100) act.at = keep;   // seamless steps
                }
                if (act.a == NONE || gt - act.at < act.dur) break;
            }
            if (phase == PLAY && play_ms >= level_ms) {
                phase = TIMEUP; phase_at = gt;
                if (is_human && points > best_score) best_score = points;
            }
            break;
        }
        case WIN:
            if (gt - phase_at >= WIN_MS) { level++; new_level(gt); }
            break;
        case TIMEUP:
            if (gt - phase_at >= TIMEUP_MS) { phase = OVER; phase_at = gt; }
            break;
        case OVER:
            if (!is_human && gt - phase_at > 3500) new_game(false);
            else if (is_human && millis() - last_input > IDLE_MS && gt - phase_at > 3500) new_game(false);
            break;
    }
}

// --- rendering ---

RGB wall_tex(uint8_t tile, int u, int v, uint32_t t) {
    if (tile == EXIT) {                                          // a green door with a frame and slats
        if (u == 0 || u == 7 || v == 0) return RGB{90, 90, 100};
        int k = 200 + (int)(56 * sinf(t / 220.0f));
        RGB g = (u % 2) ? RGB{40, 210, 90} : RGB{20, 140, 60};
        if (v == 4 && u == 5) g = RGB{255, 230, 120};           // the handle
        return scale(g, k);
    }
    RGB base = tile == BLUE ? RGB{60, 85, 190} : tile == MOSS ? RGB{90, 120, 80} : RGB{125, 120, 115};
    bool mortar = (v % 4 == 3) || (u == ((v / 4) % 2 ? 6 : 2));
    if (mortar) return scale(base, 110);
    int brick = (v / 4) * 3 + (u + ((v / 4) % 2 ? 2 : 6)) / 4;
    return scale(base, 220 + (int)((brick * 37) % 36));         // each brick a little different
}

const uint8_t GEM[7] = {0b0001000, 0b0011100, 0b0111110, 0b1111111, 0b0111110, 0b0011100, 0b0001000};

void render(Canvas& c) {
    // Camera from the current action (eased).
    float fx = px + 0.5f, fy = py + 0.5f, ang = heading * 1.5707963f;
    if (phase == PLAY && act.a != NONE) {
        float k = (float)(gt - act.at) / act.dur;
        if (k > 1) k = 1;
        k = k * k * (3 - 2 * k);
        if (act.a == MOVE) { fx += DX[heading] * k; fy += DY[heading] * k; }
        else if (act.a == BUMP) { float b = 0.12f * sinf(k * 3.14159f); fx += DX[heading] * b; fy += DY[heading] * b; }
        else ang += act.turn * 1.5707963f * k;
    }
    float dx = sinf(ang), dy = -cosf(ang);                          // heading 0 = up (-y)
    float plx = cosf(ang) * FOV, ply = sinf(ang) * FOV;              // to the right of the view

    const int H = Canvas::H, HZ = H / 2;
    for (int y = 0; y < H; y++) {                                   // ceiling and floor
        RGB col = y < HZ ? mix(RGB{46, 44, 56}, RGB{8, 8, 12}, y * 256 / HZ)
                         : mix(RGB{14, 11, 8}, RGB{80, 62, 44}, (y - HZ) * 256 / HZ);
        c.hline(0, y, Canvas::W, col);
    }
    for (int x = 0; x < Canvas::W; x++) {                           // walls, one ray per column
        float cam = 2.0f * (x + 0.5f) / Canvas::W - 1.0f;
        float rx = dx + plx * cam, ry = dy + ply * cam;
        int mx = (int)fx, my = (int)fy;
        float ddx = rx == 0 ? 1e30f : fabsf(1 / rx), ddy = ry == 0 ? 1e30f : fabsf(1 / ry);
        int sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1;
        float sdx = rx < 0 ? (fx - mx) * ddx : (mx + 1 - fx) * ddx;
        float sdy = ry < 0 ? (fy - my) * ddy : (my + 1 - fy) * ddy;
        int side = 0;
        uint8_t tile = STONE;
        for (int i = 0; i < 64; i++) {
            if (sdx < sdy) { sdx += ddx; mx += sx; side = 0; } else { sdy += ddy; my += sy; side = 1; }
            if (mx < 0 || my < 0 || mx >= m || my >= m) break;
            if (map_[my][mx] != FLOOR) { tile = map_[my][mx]; break; }
        }
        float d = side == 0 ? sdx - ddx : sdy - ddy;
        if (d < 0.05f) d = 0.05f;
        zbuf[x] = d;
        float wx = side == 0 ? fy + d * ry : fx + d * rx;
        wx -= floorf(wx);
        int u = (int)(wx * 8);
        if ((side == 0 && rx > 0) || (side == 1 && ry < 0)) u = 7 - u;
        int lh = (int)(H / d);
        int y0 = HZ - lh / 2, y1 = y0 + lh;
        int shade = 256 - (int)(d * 26);                            // fog
        if (shade < 36) shade = 36;
        if (side == 1) shade = shade * 3 / 4;
        for (int y = y0 < 0 ? 0 : y0; y < (y1 > H ? H : y1); y++) {
            int v = (y - y0) * 8 / lh;
            c.set(x, y, scale(wall_tex(tile, u, v, gt), shade));
        }
    }
    // Gems: billboards, nearest drawn last.
    float inv = 1.0f / (plx * dy - dx * ply);
    int order[MAX_GEMS], n = 0;
    float depth[MAX_GEMS];
    for (int i = 0; i < gems; i++) {
        if (!gem_on[i]) continue;
        float rx = gem_x[i] + 0.5f - fx, ry = gem_y[i] + 0.5f - fy;
        depth[i] = inv * (-ply * rx + plx * ry);
        int j = n++;
        while (j > 0 && depth[order[j - 1]] < depth[i]) { order[j] = order[j - 1]; j--; }
        order[j] = i;
    }
    for (int o = 0; o < n; o++) {
        int i = order[o];
        float rx = gem_x[i] + 0.5f - fx, ry = gem_y[i] + 0.5f - fy;
        float tx = inv * (dy * rx - dx * ry), tz = depth[i];
        if (tz < 0.2f) continue;
        int sxc = (int)(Canvas::W / 2 * (1 + tx / tz));
        int size = (int)(H / tz * 0.32f);
        if (size < 2) size = 2;
        float bob = sinf(gt / 260.0f + i) * 0.05f;
        int cy = HZ + (int)(H / tz * (0.22f + bob));
        int shade = 256 - (int)(tz * 22);
        if (shade < 60) shade = 60;
        for (int sx = 0; sx < size; sx++) {
            int x = sxc - size / 2 + sx;
            if (x < 0 || x >= Canvas::W || zbuf[x] < tz) continue;
            int gx = sx * 7 / size;
            for (int sy = 0; sy < size; sy++) {
                int gy = sy * 7 / size;
                if (!(GEM[gy] >> (6 - gx) & 1)) continue;
                bool glint = (gx + gy == 4 + (int)(gt / 180) % 4);
                RGB col = glint ? RGB{255, 255, 220} : (gx < 3 ? RGB{255, 215, 60} : RGB{220, 150, 20});
                c.set(x, cy - size / 2 + sy, scale(col, shade));
            }
        }
    }
}

void tint_all(Canvas& c, RGB to, int k) {
    for (int y = 0; y < Canvas::H; y++)
        for (int x = 0; x < Canvas::W; x++) c.set(x, y, mix(c.get(x, y), to, k));
}

}  // namespace

void draw(Canvas& c, uint32_t ms) {
    uint32_t d = ms - last_ms;
    last_ms = ms;
    gt += d > 100 ? 20 : d;                                     // paused while the screen is away
    if (!started) new_game(false);
    update();

    if (phase == OVER) { games::game_over(c, gt - phase_at, points, is_human, best_score); return; }
    if (phase == INTRO) {
        uint32_t t = gt - phase_at;
        char s[12];
        snprintf(s, sizeof(s), "LEVEL %d", level);
        int k = t < 300 ? t * 256 / 300 : 256;
        c.text_center(9, s, scale(RGB{255, 220, 60}, k));
        snprintf(s, sizeof(s), "%u", points);
        c.text_center(18, s, scale(col::DIM, k));
        if (is_human) c.text_center(25, "P1", scale(RGB{80, 150, 255}, k));
        return;
    }
    render(c);
    // time bar along the top
    uint32_t left = play_ms < level_ms ? level_ms - play_ms : 0;
    int w = (int)((uint64_t)left * Canvas::W / level_ms);
    bool hurry = left < 10000;
    RGB bar = hurry ? ((gt / 200) % 2 ? RGB{255, 60, 40} : RGB{120, 20, 10}) : is_human ? RGB{80, 150, 255} : RGB{70, 220, 110};
    c.hline(0, 0, Canvas::W, RGB{0, 0, 0});
    c.hline(0, 0, w, bar);
    if (gt - flash_at < 250) tint_all(c, RGB{255, 220, 80}, 120 - (int)(gt - flash_at) * 120 / 250);
    if (phase == WIN) tint_all(c, col::WHITE, (int)((gt - phase_at) * 256 / WIN_MS));
    if (phase == TIMEUP) {
        tint_all(c, RGB{120, 0, 0}, 140 + (int)((gt - phase_at) * 116 / TIMEUP_MS));
        c.text_center(13, "TIME", RGB{255, 220, 200});
    }
}

void input(Dir d) {
    last_input = millis();
    if (!is_human || phase == OVER) { new_game(true); return; }
    if (queued < 2) queue[queued++] = d;
}

bool human() { return is_human && millis() - last_input < IDLE_MS + 4000; }
void quit() { if (is_human) { is_human = false; started = false; } }
uint16_t score() { return points; }
uint16_t best() { return best_score; }

}  // namespace maze
