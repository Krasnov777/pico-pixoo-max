// SNAKE screen: a snake game on a 15x15 board of 2x2-pixel cells. The device
// plays it itself (shortest path to the apple, as long as it can still reach
// its own tail; after a random number of apples it gets careless and crashes).
// Any arrow from the web page (POST /api/game?dir=) hands the snake to a
// human until the game is over and nobody has pressed anything for a while.
// All state is static (no big objects on core 0's stack).
#pragma once
#include <stdint.h>
#include "gfx.h"

namespace snake {

enum Dir : int8_t { UP, RIGHT, DOWN, LEFT };

void draw(Canvas& c, uint32_t ms);   // advances the game to `ms`, then draws it
void input(Dir d);                   // a human takes over (or steers)
bool human();                        // a human game is running or just ended
uint16_t score();
uint16_t best();                     // best human score since boot

}  // namespace snake
