#include "games.h"
#include <stdio.h>

namespace games {

const char* name(Id g) { return g == SNAKE ? "snake" : g == BLOCKS ? "blocks" : g == SHOOTER ? "shooter" : "maze"; }

void draw(Id g, Canvas& c, uint32_t ms) {
    switch (g) {
        case SNAKE:   snake::draw(c, ms); break;
        case BLOCKS:  blocks::draw(c, ms); break;
        case SHOOTER: shooter::draw(c, ms); break;
        case MAZE:    maze::draw(c, ms); break;
        default: break;
    }
}

void input(Id g, Dir d) {
    if (g != SNAKE) snake::quit();
    if (g != BLOCKS) blocks::quit();
    if (g != SHOOTER) shooter::quit();
    if (g != MAZE) maze::quit();
    switch (g) {
        case SNAKE:   snake::input(d); break;
        case BLOCKS:  blocks::input(d); break;
        case SHOOTER: shooter::input(d); break;
        case MAZE:    maze::input(d); break;
        default: break;
    }
}

int human_game() {
    if (snake::human()) return SNAKE;
    if (blocks::human()) return BLOCKS;
    if (shooter::human()) return SHOOTER;
    if (maze::human()) return MAZE;
    return -1;
}

uint16_t score(Id g) { return g == SNAKE ? snake::score() : g == BLOCKS ? blocks::score() : g == SHOOTER ? shooter::score() : maze::score(); }
uint16_t best(Id g) { return g == SNAKE ? snake::best() : g == BLOCKS ? blocks::best() : g == SHOOTER ? shooter::best() : maze::best(); }

void frame(Canvas& c, int x0, int y0, int x1, int y1, RGB col) {
    for (int x = x0; x <= x1; x++) { c.set(x, y0, col); c.set(x, y1, col); }
    for (int y = y0; y <= y1; y++) { c.set(x0, y, col); c.set(x1, y, col); }
}

void game_over(Canvas& c, uint32_t since, uint16_t score, bool human, uint16_t best) {
    bool blink = since > 2000 && (since / 300) % 2;
    if (!blink) { c.text_center(5, "GAME", RGB{255, 70, 70}); c.text_center(12, "OVER", RGB{255, 70, 70}); }
    char s[12];
    snprintf(s, sizeof(s), "%02u", score);
    c.text_center(20, s, RGB{255, 220, 60});
    if (human) {
        snprintf(s, sizeof(s), "HI %u", best);
        c.text_center(26, s, col::DIM);
    }
}

}  // namespace games
