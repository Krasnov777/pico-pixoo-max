#!/usr/bin/env python3
"""Original 32x32 arcade-style animations for the panel (games that play
themselves). Drawn procedurally, frame by frame.

    python3 tools/make_game_gifs.py [out_dir]        # default: ../gifs/

dungeon: a first-person walk around a stone corridor (a little raycaster, the
technique of early-90s shooters), torches on the walls, an original one-eyed
slime that gets zapped by a crystal blaster. The walk is a closed loop.

snake: a self-playing snake on a 15x15 board of 2x2-pixel cells. A small AI
(shortest path to the apple, but only if it can still reach its own tail
afterwards) eats a dozen apples, then gets greedy and crashes. GAME OVER and
the score follow, then it starts again. The game is seeded, so the GIF is the
same every time.
"""
import math, os, random, sys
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


# ── dungeon: a tiny raycaster ────────────────────────────────────────────────
DMAP = ["#######",
        "#.....#",
        "T.###.T",
        "#.###.#",
        "T.###.T",
        "#.....#",
        "##T#T##"]


def stone(u, v, kind, t, side):
    """Wall texture: offset stone blocks with mortar, torches on 'T' walls."""
    row = int(v * 4)
    uu = (u + (0.5 if row % 2 else 0)) % 1
    mortar = (v * 4) % 1 < 0.14 or (uu * 2) % 1 < 0.07
    base = ((92, 84, 74), (80, 76, 70), (70, 78, 66))[(row * 2 + int(uu * 2)) % 3]   # warm grey, one mossy
    c = (26, 24, 28) if mortar else base
    if kind == "T" and 0.38 < u < 0.62:
        if 0.55 < v < 0.75:
            c = (110, 70, 40)                                   # holder
        elif 0.28 < v <= 0.55:
            fl = 0.5 + 0.5 * math.sin(t * 2.3 + u * 9)          # flame flicker
            c = mix((255, 140, 30), (255, 230, 120), fl) if v > 0.36 or fl > 0.5 else c
    if side:
        c = tuple(int(x * 0.72) for x in c)
    return c


def dungeon(out):
    N_SIDE, TURN = 16, 8                                        # walk frames per side, turn frames
    path = []                                                   # (x, y, angle) per frame, clockwise loop
    corners = [(1.5, 1.5), (5.5, 1.5), (5.5, 5.5), (1.5, 5.5)]
    for k in range(4):
        (x0, y0), (x1, y1) = corners[k], corners[(k + 1) % 4]
        a = k * math.pi / 2
        for i in range(N_SIDE):
            f = i / N_SIDE
            path.append((x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, a, i))
        for i in range(TURN):
            ang = a + (math.pi / 2) * (0.5 - 0.5 * math.cos(math.pi * (i + 1) / TURN))
            path.append((x1, y1, ang, None))
    slime = [5.5, 4.5]                                          # waits on the second side
    frames = []
    total = len(path)
    zap0 = N_SIDE + TURN + 1                                    # frame the blaster fires (slime still far)
    splat_at = None
    for fi, (px, py, ang, step) in enumerate(path):
        t = fi * 2 * math.pi / total
        f = F((0, 0, 0))
        for y in range(16):                                     # ceiling, floor
            for x in range(32):
                f.set(x, y, (14, 14, 22) if y < 10 else (20, 20, 30))
                f.set(x, 31 - y, (46, 36, 30) if y < 6 else (34, 27, 24) if y < 11 else (24, 20, 18))
        zbuf = [99.0] * 32
        dx, dy = math.cos(ang), math.sin(ang)
        plx, ply = -dy * 0.66, dx * 0.66
        for col in range(32):
            cam = 2 * (col + 0.5) / 32 - 1
            rx, ry = dx + plx * cam, dy + ply * cam
            mx, my = int(px), int(py)
            ddx, ddy = abs(1 / rx) if rx else 1e9, abs(1 / ry) if ry else 1e9
            sx, sy = (1 if rx > 0 else -1), (1 if ry > 0 else -1)
            sdx = ((mx + 1 - px) if rx > 0 else (px - mx)) * ddx
            sdy = ((my + 1 - py) if ry > 0 else (py - my)) * ddy
            while True:
                if sdx < sdy:
                    sdx += ddx; mx += sx; side = 0
                else:
                    sdy += ddy; my += sy; side = 1
                if DMAP[my][mx] != ".":
                    break
            dist = (sdx - ddx) if side == 0 else (sdy - ddy)
            dist = max(dist, 0.05)
            zbuf[col] = dist
            hit = (py + dist * ry) if side == 0 else (px + dist * rx)
            u = hit - math.floor(hit)
            h = 32 / dist
            top = 16 - h / 2
            shade = max(0.2, min(1.0, round(1.2 / dist * 5) / 5))
            for y in range(max(0, int(top)), min(32, int(top + h) + 1)):
                v = (y + 0.5 - top) / h
                if 0 <= v < 1:
                    c = stone(u, v, DMAP[my][mx], t * 4, side)
                    f.set(col, y, tuple(int(ch * shade) for ch in c))
        # the slime: bounces, gets zapped, splats
        age = fi - zap0
        if fi < zap0 + 3 or fi > total - 2:
            sx_, sy_ = slime[0] - px, slime[1] - py
            inv = 1 / (plx * dy - dx * ply)
            tx_ = inv * (dy * sx_ - dx * sy_)
            tz = inv * (-ply * sx_ + plx * sy_)
            if tz > 0.2:
                scr = int(16 * (1 + tx_ / tz))
                size = max(4, int(18 / tz))
                if age == 2:
                    splat_at = (scr, 16 + int(10 / tz) - size // 2)
                bounce = int(abs(math.sin(fi * 0.9)) * 2 / tz * 2)
                for j in range(size):
                    for i in range(size):
                        xx, yy = scr - size // 2 + i, 16 + int(10 / tz) - size + j - bounce
                        if not (0 <= xx < 32) or tz > zbuf[xx]:
                            continue
                        nx, ny = (i + 0.5) / size * 2 - 1, (j + 0.5) / size * 2 - 1
                        if nx * nx + (ny + 0.25) ** 2 * 1.1 > 1 or ny > 0.85:   # blob shape, flat bottom
                            continue
                        c = (150, 70, 220) if ny > -0.3 else (180, 100, 240)
                        if nx * nx + (ny + 0.2) ** 2 < 0.12:
                            c = (250, 250, 255)                                    # eye
                            if (nx - 0.05) ** 2 + (ny + 0.15) ** 2 < 0.03:
                                c = (20, 20, 30)
                        if age == 2:
                            c = mix(c, (255, 255, 255), 0.6)                     # hit flash
                        f.set(xx, yy, c)
        if splat_at and 3 <= age < 11:                          # splat particles where it was
            rnd = random.Random(age)
            for k in range(12):
                a2 = k * 2 * math.pi / 12 + rnd.random() * 0.3
                r = (age - 2) * 1.2
                f.set(int(splat_at[0] + math.cos(a2) * r), int(splat_at[1] + math.sin(a2) * r * 0.7 + (age - 3) * 0.6),
                      (120, 230, 90) if k % 2 else (170, 90, 240))
        # crystal blaster, bobbing while walking
        bob = int(round(abs(math.sin(fi * math.pi / 4)))) if step is not None else 0
        gx, gy = 13, 24 + bob
        BLASTER = ["...cc...", "..cwwc..", "..cwwc..", "..cccc..", ".gggggg.", "gddddddg", "gddrrddg", "gddddddg"]
        cols = {"c": (90, 220, 255), "w": (220, 250, 255), "g": (150, 150, 165), "d": (70, 72, 90), "r": (255, 80, 80)}
        firing = 0 <= age < 3
        for j, row in enumerate(BLASTER):
            for i, ch in enumerate(row):
                if ch != ".":
                    c = cols[ch]
                    if firing and ch in "cw":
                        c = (255, 255, 255)
                    f.set(gx + i, gy + j, c)
        if firing:                                              # muzzle flash and the bolt
            for k in range(3):
                f.set(gx + 3, gy - 1 - k, (255, 255, 180)); f.set(gx + 4, gy - 1 - k, (255, 255, 180))
            for k in range(age * 3 + 2):                       # the bolt flies towards the slime
                f.set(16, 22 - k, (120, 240, 255))
        frames.append(f)
    return save("dungeon", frames, 80, out)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "gifs")
    os.makedirs(out, exist_ok=True)
    snake(out)
    dungeon(out)
