#!/usr/bin/env python3
"""Original 32x32 arcade-style animations for the panel (games that play
themselves). Drawn procedurally, frame by frame.

    python3 tools/make_game_gifs.py [out_dir]        # default: ../gifs/

snake: a self-playing snake on a 15x15 board of 2x2-pixel cells. A small AI
(shortest path to the apple, but only if it can still reach its own tail
afterwards) eats a dozen apples, then gets greedy and crashes. GAME OVER and
the score follow, then it starts again. The game is seeded, so the GIF is the
same every time.
"""
import os, random, sys
from collections import deque

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_city_gifs import F, mix, save  # noqa: E402

N = 15                       # board cells; cell (cx, cy) is pixels 1+2cx .. 2+2cx
BORDER = (28, 70, 44)
HEAD = (215, 255, 215)
BODY, TAIL = (70, 230, 100), (20, 85, 40)
APPLE, APPLE_HI = (255, 45, 45), (255, 140, 120)
SPARK = (255, 220, 60)

FONT = {  # 3x5, rows top first, bit 2 = left (same font as the firmware)
    "0": 0o75557, "1": 0o26227, "2": 0o71747, "3": 0o71717, "4": 0o55711, "5": 0o74717, "6": 0o74757,
    "7": 0o71222, "8": 0o75757, "9": 0o75717, "G": 0o34553, "A": 0o25755, "M": 0o57755, "E": 0o74647,
    "O": 0o25552, "V": 0o55552, "R": 0o65655, "S": 0o34216, "C": 0o34443,
}


def text(f, y, s, c):
    x = (32 - (len(s) * 4 - 1)) // 2
    for ch in s:
        g = FONT[ch]
        for r in range(5):
            for k in range(3):
                if (g >> (12 - r * 3)) & (4 >> k):
                    f.set(x + k, y + r, c)
        x += 4


def cell(f, cx, cy, c):
    f.rect(1 + 2 * cx, 1 + 2 * cy, 2, 2, c)


def board(f):
    for i in range(32):
        for x, y in ((i, 0), (i, 31), (0, i), (31, i)):
            f.set(x, y, BORDER)


def neighbours(p):
    x, y = p
    for d in ((1, 0), (0, 1), (-1, 0), (0, -1)):
        q = (x + d[0], y + d[1])
        if 0 <= q[0] < N and 0 <= q[1] < N:
            yield q


def bfs(start, goal, blocked):
    prev = {start: None}
    dq = deque([start])
    while dq:
        p = dq.popleft()
        if p == goal:
            path = []
            while p != start:
                path.append(p); p = prev[p]
            return path[::-1]
        for q in neighbours(p):
            if q not in prev and (q not in blocked or q == goal):
                prev[q] = p; dq.append(q)
    return None


def safe_after(snake, path, grows):
    """Follow `path`; can the head still reach the tail afterwards?"""
    s = list(snake)
    for i, p in enumerate(path):
        s.insert(0, p)
        if not (grows and i == len(path) - 1):
            s.pop()
    return bfs(s[0], s[-1], set(s[1:-1])) is not None


def next_move(snake, apple):
    body = set(snake[:-1])                       # the tail cell frees up as we move
    path = bfs(snake[0], apple, body)
    if path and safe_after(snake, path, True):
        return path[0]
    # No safe path to the apple: stall by following the tail the long way round.
    best, best_d = None, -1
    for q in neighbours(snake[0]):
        if q in body:
            continue
        s = [q] + snake[:-1]
        tail_path = bfs(q, s[-1], set(s[1:-1]))
        if tail_path is not None:
            d = abs(q[0] - apple[0]) + abs(q[1] - apple[1])
            if d > best_d:
                best, best_d = q, d
    return best


def snake(out, apples_to_win=12, seed=7):
    rnd = random.Random(seed)
    s = [(5, 7), (4, 7), (3, 7)]
    free = lambda: [(x, y) for x in range(N) for y in range(N) if (x, y) not in s]
    apple = rnd.choice(free())
    frames, score, t, pop = [], 0, 0, None

    def draw(sn, ap, flash=None, spark=None):
        f = F(); board(f)
        n = len(sn)
        for i, p in enumerate(reversed(sn)):     # tail first, head on top
            k = n - 1 - i
            c = HEAD if k == 0 else mix(BODY, TAIL, round((k - 1) / max(1, n - 2) * 4) / 4)   # 5 shades: small GIF
            cell(f, *p, flash or c)
        if ap:
            cell(f, *ap, APPLE_HI if (t // 3) % 2 else APPLE)
        if spark:
            x, y = 1 + 2 * spark[0], 1 + 2 * spark[1]
            for dx, dy in ((-1, -1), (2, -1), (-1, 2), (2, 2)):
                f.set(x + dx, y + dy, SPARK)
        return f

    for _ in range(4):                           # a short pause on the start position
        frames.append(draw(s, apple)); t += 1
    greedy = False
    while True:
        if greedy:                               # beaten the target: charge straight into the wall
            d = (s[0][0] - s[1][0], s[0][1] - s[1][1])
            nxt = (s[0][0] + d[0], s[0][1] + d[1])
        else:
            nxt = next_move(s, apple)
        if nxt is None or not (0 <= nxt[0] < N and 0 <= nxt[1] < N) or nxt in s[:-1]:
            break                                # crash
        s.insert(0, nxt)
        if nxt == apple:
            score += 1
            pop = (nxt, 2)
            if score >= apples_to_win:
                greedy, apple = True, None
            else:
                apple = rnd.choice(free())
        else:
            s.pop()
        spark = pop[0] if pop and pop[1] > 0 else None
        if pop:
            pop = (pop[0], pop[1] - 1)
        frames.append(draw(s, apple, spark=spark)); t += 1

    # crash: flash, then the snake crumbles from the tail
    for k in range(6):
        frames.append(draw(s, None, flash=(255, 60, 60) if k % 2 == 0 else (255, 255, 255))); t += 1
    while len(s) > 1:
        s = s[:-2] if len(s) > 2 else s[:1]
        frames.append(draw(s, None, flash=(150, 40, 40))); t += 1
    # GAME OVER, then the score
    for k in range(22):
        f = F(); board(f)
        on = k < 14 or k % 2 == 0
        if on:
            text(f, 5, "GAME", (255, 70, 70))
            text(f, 12, "OVER", (255, 70, 70))
        text(f, 22, "%02d" % score, SPARK if k >= 4 else (0, 0, 0))
        frames.append(f)
    for k in range(3):                           # dim out to an empty board, then the loop restarts
        f = F(); board(f)
        text(f, 22, "%02d" % score, mix(SPARK, (0, 0, 0), (k + 1) / 3))
        frames.append(f)
    return save("snake", frames, 90, out, diff=True)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "gifs")
    os.makedirs(out, exist_ok=True)
    snake(out)
