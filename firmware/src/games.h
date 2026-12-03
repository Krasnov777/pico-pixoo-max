// The game screens (SNAKE, BLOCKS, SHOOTER, MAZE). Each game plays itself when
// nobody is playing; an arrow from the web page (POST /api/game?game=&dir=)
// hands it to a human until the game is over and nobody has pressed anything
// for a while. A game's clock only runs while it is drawn, so it pauses when
// its screen is not shown. All game state is static (core 0's stack is small).
#pragma once
#include <stdint.h>
#include "gfx.h"

namespace games {

enum Dir : int8_t { UP, RIGHT, DOWN, LEFT };
enum Id : uint8_t { SNAKE, BLOCKS, SHOOTER, MAZE, COUNT };

const char* name(Id g);                  // "snake", "blocks", "shooter", "maze"
void draw(Id g, Canvas& c, uint32_t ms);  // advances the game to `ms`, then draws it
void input(Id g, Dir d);                 // a human takes over (the other games go back to the AI)
int  human_game();                       // the game a human is playing, or -1
uint16_t score(Id g);
uint16_t best(Id g);                     // best human score since boot

// Shared drawing helpers
void frame(Canvas& c, int x0, int y0, int x1, int y1, RGB col);   // 1 px rectangle outline
void game_over(Canvas& c, uint32_t since_ms, uint16_t score, bool human, uint16_t best);

}  // namespace games

// Each game implements this (snake.cpp, blocks.cpp, shooter.cpp, maze.cpp).
#define GAME_API(ns)                                   \
    namespace ns {                                     \
    void draw(Canvas& c, uint32_t ms);                 \
    void input(games::Dir d);                          \
    bool human();                                      \
    void quit();   /* human leaves: the AI plays */    \
    uint16_t score();                                  \
    uint16_t best();                                   \
    }
GAME_API(snake)
GAME_API(blocks)
GAME_API(shooter)
GAME_API(maze)
