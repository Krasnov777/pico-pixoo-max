#!/usr/bin/env python3
"""Ten original 32x32 pixel-art animations for the panel: Soviet panel blocks
at night and a cyberpunk set. Drawn procedurally, frame by frame.

    python3 tools/make_city_gifs.py [out_dir]        # default: ../gifs/

Every animation loops seamlessly: all motion has a period that divides the
frame count, and random window switches are undone in the second half.
"""
import math, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gif32  # noqa: E402  (encoder, median cut)

W = H = 32
BLACK = (0, 0, 0)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


class F:
    def __init__(self, bg=BLACK):
        self.p = [bg] * (W * H)

    def copy(self):
        f = F(); f.p = self.p[:]; return f

    def set(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.p[y * W + x] = c

    def get(self, x, y):
        return self.p[y * W + x] if 0 <= x < W and 0 <= y < H else BLACK

    def rect(self, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                self.set(i, j, c)

    def blend(self, x, y, c, t):
        if 0 <= x < W and 0 <= y < H:
            self.p[y * W + x] = mix(self.p[y * W + x], c, t)

    def glow(self, x, y, c, r=2, k=0.35):
        """Soft halo around a bright pixel (neon look)."""
        for j in range(-r, r + 1):
            for i in range(-r, r + 1):
                d = math.hypot(i, j)
                if 0 < d <= r + 0.3:
                    self.blend(x + i, y + j, c, k * (1 - d / (r + 0.6)))

    def sky(self, top, bottom, y0=0, y1=H, dither=True):
        """Vertical gradient with ordered dithering between bands."""
        bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
        steps = 6
        for y in range(y0, y1):
            t = (y - y0) / max(1, y1 - y0 - 1) * steps
            for x in range(W):
                band = int(t) + (1 if dither and (t - int(t)) * 16 > bayer[y % 4][x % 4] else 0)
                self.set(x, y, mix(top, bottom, band / steps))


GLYPH = {"O": 0o25552, "P": 0o65644, "E": 0o74647, "N": 0o65555, "2": 0o71747, "4": 0o55711, "H": 0o55755,
         "/": 0o11244, "7": 0o71222}


def text(f, x, y, s, c, scale=1):
    for ch in s:
        g = GLYPH.get(ch, 0)
        for r in range(5):
            row = (g >> (12 - r * 3)) & 7
            for k in range(3):
                if row & (4 >> k):
                    for dy in range(scale):
                        for dx in range(scale):
                            f.set(x + k * scale + dx, y + r * scale + dy, c)
        x += 4 * scale


def save(name, frames, delay, out, diff=False):
    hist = {}
    for f in frames:
        for c in f.p:
            hist[c] = hist.get(c, 0) + 1
    pal = sorted(hist) if len(hist) <= 255 else gif32.median_cut(hist, 255)
    look = {}

    def near(c):
        if c not in look:
            look[c] = min(range(len(pal)), key=lambda i: sum((c[j] - pal[i][j]) ** 2 for j in range(3)))
        return look[c]
    size = gif32.write_gif(os.path.join(out, name + ".gif"), [([near(c) for c in f.p], delay) for f in frames], pal, diff)
    print(f"{name}.gif: {len(frames)} frames, {len(pal)} colours, {size / 1024:.1f} KB")
    return size


# ── shared pieces ────────────────────────────────────────────────────────────
def snowflakes(n, frames, seed, speed=(1, 2)):
    """Flakes whose fall period divides `frames`, so the loop is seamless."""
    rnd = random.Random(seed)
    fl = []
    for _ in range(n):
        v = rnd.choice(speed)                  # px per frame; H*... wraps at H*k/v frames
        fl.append((rnd.randrange(W), rnd.randrange(H * 4), v, rnd.random() < 0.3))
    def pos(t, f):
        x, y0, v, big = f
        y = (y0 + t * v * H // frames * (frames // H if frames >= H else 1)) % (H * 1)
        return x, y, big
    return fl


def snow_at(f, flakes, t, n_frames, col=(235, 240, 255), drift=True):
    for x0, y0, v, big in flakes:
        y = (y0 + t * v * (H // 16)) % H if n_frames % 16 == 0 else (y0 + t * v) % H
        x = (x0 + (int(math.sin((t + y0) * 2 * math.pi / n_frames * 2) * 1.2) if drift else 0)) % W
        f.blend(x, y, col, 0.95 if big else 0.7)


def windows_schedule(cells, n_frames, seed, toggles=10, lit=0.55):
    """Initial on/off per window + toggles in the first half, undone in mirror order."""
    rnd = random.Random(seed)
    state = {c: rnd.random() < lit for c in cells}
    kind = {c: rnd.choice(("warm", "warm", "warm", "amber", "tv")) for c in cells}
    half = n_frames // 2
    events = sorted((rnd.randrange(1, half), rnd.choice(cells)) for _ in range(toggles))
    events += [(n_frames - t, c) for t, c in reversed(events)]   # undo -> seamless loop
    timeline = []
    s = dict(state)
    ev = list(events)
    for t in range(n_frames):
        while ev and ev[0][0] == t:
            c = ev.pop(0)[1]; s[c] = not s[c]
        timeline.append(dict(s))
    return timeline, kind


def tower(f, x0, w, y, body, rim, roof_light=None):
    """Building silhouette with a lit left edge and a roof line, so it reads against the sky."""
    f.rect(x0, y, w, H - y, body)
    f.rect(x0, y, 1, H - y, rim)
    f.rect(x0, y, w, 1, rim)
    if roof_light:
        f.set(x0 + w // 2, y - 1, roof_light)


WARM, AMBER, TV = (255, 214, 120), (255, 160, 70), (120, 170, 255)


def window_color(kind, t, cell):
    if kind == "warm":
        return WARM
    if kind == "amber":
        return AMBER
    k = 0.75 + 0.25 * math.sin(t * 1.7 + cell[0] * 3 + cell[1])          # TV flicker
    return mix((40, 60, 110), TV, k)


# ── 1: panelka-night ─────────────────────────────────────────────────────────
def panelka_night(out):
    N = 48
    rnd = random.Random(1)
    base = F()
    base.sky((6, 8, 24), (28, 30, 70), 0, 22)
    base.rect(0, 22, W, 10, (28, 30, 70))
    for _ in range(14):                                       # stars
        base.set(rnd.randrange(W), rnd.randrange(14), (180, 190, 230))
    for j in range(-2, 3):                                    # moon
        for i in range(-2, 3):
            if i * i + j * j <= 5:
                base.set(26 + i, 4 + j, (235, 230, 200))
    base.glow(26, 4, (200, 200, 255), r=3, k=0.18)
    # the block: 8 columns x 8 floors, panel seams, roof, entrance
    bx, by, bw, bh = 3, 6, 26, 24
    wall, seam, roof = (62, 66, 88), (48, 51, 70), (40, 42, 58)
    base.rect(bx, by, bw, bh, wall)
    base.rect(bx - 1, by - 1, bw + 2, 1, roof)
    for y in range(by + 2, by + bh, 3):
        base.rect(bx, y, bw, 1, seam)
    for x in range(bx + 6, bx + bw, 7):
        base.rect(x, by, 1, bh, seam)
    base.rect(bx + bw, by, 1, bh, (40, 43, 60))              # shade side
    cells = [(bx + 2 + c * 3, by + 3 + r * 3) for r in range(7) for c in range(8)]
    base.rect(14, 28, 4, 2, (30, 26, 22))                     # entrance
    base.rect(15, 28, 2, 2, (255, 200, 110))
    base.glow(15, 27, (255, 200, 120), r=2, k=0.3)
    base.rect(0, 30, W, 2, (200, 210, 235))                   # snow on the ground
    for x in range(bx - 1, bx + bw + 1):
        base.set(x, by - 2, (210, 220, 240))                  # snow on the roof
    timeline, kind = windows_schedule(cells, N, seed=11, toggles=12)
    flakes = snowflakes(18, N, seed=3)
    frames = []
    for t in range(N):
        f = base.copy()
        for c in cells:
            x, y = c
            if timeline[t][c]:
                col = window_color(kind[c], t, c)
                f.rect(x, y, 2, 2, col)
                f.set(x, y + 1, mix(col, BLACK, 0.25))
            else:
                f.rect(x, y, 2, 2, (24, 26, 40))
        for i in range(14):                                   # twinkle
            pass
        snow_at(f, flakes, t, N)
        frames.append(f)
    return save("panelka-night", frames, 140, out)


# ── 2: panelka-snow (dusk, two blocks, street lamp) ──────────────────────────
def panelka_snow(out):
    N = 48
    base = F()
    base.sky((40, 30, 70), (160, 90, 110), 0, 20)
    base.sky((160, 90, 110), (230, 150, 120), 20, 26)
    blocks = [(1, 9, 13, 21), (17, 5, 14, 25)]
    cells = []
    for bx, by, bw, bh in blocks:
        base.rect(bx, by, bw, bh, (70, 66, 92))
        for y in range(by + 2, by + bh, 3):
            base.rect(bx, y, bw, 1, (58, 55, 78))
        for x in range(bx, bx + bw):
            base.set(x, by - 1, (225, 225, 240))
        cells += [(bx + 1 + c * 3, by + 3 + r * 3) for r in range((bh - 4) // 3) for c in range(bw // 3)]
    base.rect(0, 29, W, 3, (215, 220, 240))
    base.rect(15, 18, 1, 11, (40, 38, 50))                    # lamp post
    base.rect(14, 17, 3, 1, (40, 38, 50))
    frames = []
    rnd = random.Random(5)
    order = cells[:]; rnd.shuffle(order)
    on_at = {c: i * (N // 2) // len(order) for i, c in enumerate(order)}   # light up one by one ...
    flakes = snowflakes(26, N, seed=8, speed=(1, 1, 2))
    kind = {c: rnd.choice(("warm", "warm", "amber", "tv")) for c in cells}
    for t in range(N):
        f = base.copy()
        dark = min(1, t / (N * 0.6))                          # ... while dusk deepens
        for i in range(W * 26):
            f.p[i] = mix(f.p[i], (14, 12, 34), 0.55 * dark)
        lit_frac = t if t < N // 2 else N - t                 # and back, for the loop
        for c in cells:
            x, y = c
            on = on_at[c] <= lit_frac
            f.rect(x, y, 2, 2, window_color(kind[c], t, c) if on else (30, 30, 46))
        f.set(15, 18, (255, 220, 150))
        for j in range(19, 29):                               # lamp cone
            for i in range(-(j - 18) // 2, (j - 18) // 2 + 1):
                f.blend(15 + i, j, (255, 210, 140), 0.18)
        f.glow(15, 18, (255, 220, 150), r=3, k=0.3)
        snow_at(f, flakes, t, N)
        frames.append(f)
    return save("panelka-snow", frames, 140, out)


# ── 3: cyber-rain ────────────────────────────────────────────────────────────
def cyber_rain(out):
    N = 32
    rnd = random.Random(21)
    base = F()
    base.sky((8, 4, 26), (120, 30, 110), 0, 26)
    towers = [(0, 10, 5), (5, 4, 6), (11, 13, 4), (15, 7, 7), (22, 2, 5), (27, 11, 5)]
    lights = []
    for x, y, w in towers:
        tower(base, x, w, y, (16, 8, 30), (70, 30, 100), (255, 40, 60))
        for j in range(y + 2, 25, 2):
            for i in range(x + 1, x + w - 1, 2):
                if rnd.random() < 0.45:
                    lights.append((i, j, rnd.choice(((0, 220, 255), (255, 40, 180), (120, 90, 255), (255, 200, 80)))))
    base.rect(0, 26, W, 6, (14, 8, 26))                       # wet street
    frames = []
    drops = [(rnd.randrange(W), rnd.randrange(N)) for _ in range(34)]
    for t in range(N):
        f = base.copy()
        for i, j, c in lights:
            f.set(i, j, mix(c, BLACK, 0.35))
        on = not (t % 16 in (3, 4, 9))                        # flickering vertical sign
        for j in range(8, 20):
            col = (255, 40, 170) if on else (60, 10, 50)
            f.set(9, j, col)
            if on:
                f.glow(9, j, (255, 60, 190), r=2, k=0.12)
        for i, j, c in lights + [(9, j, (255, 40, 170)) for j in range(8, 20)]:   # reflections
            if j > 12 and (on or i != 9):
                ry = 26 + (25 - j) // 2
                if ry < H:
                    f.blend(i + (t + j) % 3 - 1, ry, c, 0.35)
        for x0, p in drops:                                   # rain: diagonal streaks
            y = (p * H // N + t * H // N * 2) % (H + 4) - 2
            x = (x0 - y // 4) % W
            f.blend(x, y, (150, 200, 255), 0.55)
            f.blend(x, y + 1, (150, 200, 255), 0.3)
        frames.append(f)
    return save("cyber-rain", frames, 80, out)


# ── 4: synthwave ─────────────────────────────────────────────────────────────
def synthwave(out):
    N = 16
    base = F()
    base.sky((12, 2, 40), (110, 20, 110), 0, 18)
    rnd = random.Random(4)
    for _ in range(10):
        base.set(rnd.randrange(W), rnd.randrange(9), (230, 200, 255))
    cx, cy, r = 16, 16, 11                                    # striped sun, half set
    for y in range(cy - r, 18):
        for x in range(cx - r, cx + r + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                k = y - (cy - 3)                              # stripes thicken towards the horizon
                gap = k >= 0 and k % 3 == 0 or (k > 4 and k % 3 == 1)
                if not gap:
                    base.set(x, y, mix((255, 235, 100), (255, 50, 140), (y - (cy - r)) / (18 - (cy - r))))
    base.glow(16, 8, (255, 120, 160), r=4, k=0.12)
    for x in range(W):                                        # mountains
        hgt = int(3 + 2.5 * math.sin(x / 3.1) + 1.5 * math.sin(x / 1.7 + 1))
        for y in range(18 - hgt, 18):
            base.set(x, y, (30, 6, 60))
    base.rect(0, 18, W, 14, (16, 2, 34))
    frames = []
    for t in range(N):
        f = base.copy()
        for k in range(8):                                    # horizontal lines, scrolling in
            z = (k + t / N) / 8
            y = 18 + int(13 * z * z)
            if y < H:
                for x in range(W):
                    f.set(x, y, mix((90, 20, 120), (255, 60, 200), z))
        for k in range(-8, 9):                                # converging verticals
            for y in range(18, H):
                x = int(16 + k * (y - 17) * 0.55)
                if 0 <= x < W:
                    f.set(x, y, mix((90, 20, 120), (255, 60, 200), (y - 18) / 14))
        frames.append(f)
    return save("synthwave", frames, 90, out)


# ── 5: neon-open ─────────────────────────────────────────────────────────────
def neon_open(out):
    N = 40
    base = F((40, 16, 18))
    for y in range(H):                                        # brick wall
        for x in range(W):
            mortar = y % 4 == 3 or (x + (4 if (y // 4) % 2 else 0)) % 8 == 7
            base.set(x, y, (26, 12, 14) if mortar else ((52, 20, 22) if (x * 7 + y * 3) % 5 else (60, 24, 26)))
    pink, cyan = (255, 70, 190), (60, 230, 255)
    frames = []
    for t in range(N):
        f = base.copy()
        buzz = t % 20 in (5, 6, 13)                           # the "P" buzzes out
        dim = t % 40 in (30, 31)                              # whole sign hiccup
        for i, ch in enumerate("OPEN"):
            off = (ch == "P" and buzz) or dim
            col = (90, 30, 70) if off else pink
            x0 = 3 + i * 7
            text(f, x0, 7, ch, col, scale=2)
            if not off:
                for dy in range(10):
                    for dx in range(6):
                        if f.get(x0 + dx, 7 + dy) == pink:
                            f.glow(x0 + dx, 7 + dy, pink, r=2, k=0.06)
        on24 = (t // 10) % 2 == 0
        text(f, 10, 22, "24/7", cyan if on24 else (20, 60, 80))
        if on24:
            for x in range(9, 25):
                for y in range(21, 28):
                    if f.get(x, y) == cyan:
                        f.glow(x, y, cyan, r=1, k=0.15)
        frames.append(f)
    return save("neon-open", frames, 90, out)


# ── 6: sky-traffic ───────────────────────────────────────────────────────────
def sky_traffic(out):
    N = 32
    rnd = random.Random(9)
    base = F()
    base.sky((6, 8, 28), (70, 40, 110), 0, 32)
    for x0, w, y in ((0, 6, 14), (6, 4, 8), (10, 7, 12), (17, 5, 5), (22, 4, 10), (26, 6, 15)):
        tower(base, x0, w, y, (10, 12, 28), (50, 60, 110), (255, 50, 50))
        for j in range(y + 1, H, 2):
            for i in range(x0 + 1, x0 + w - 1, 2):
                if rnd.random() < 0.35:
                    base.set(i, j, rnd.choice(((80, 200, 255), (255, 210, 120), (200, 90, 255))))
    lanes = [(9, 1, (255, 255, 255), (255, 40, 40)), (16, -2, (255, 230, 150), (255, 60, 60)), (23, 2, (120, 220, 255), (255, 50, 120))]
    frames = []
    for t in range(N):
        f = base.copy()
        for y, v, head, tail in lanes:
            for car in range(2):
                x = (car * 16 + t * v) % W if v > 0 else (W - 1 - (car * 16 + t * -v) % W)
                d = 1 if v > 0 else -1
                for k in range(1, 6):                         # light trail
                    f.blend(x - d * k, y, tail, 0.6 * (1 - k / 6))
                f.set(x, y, head)
                f.glow(x, y, head, r=1, k=0.3)
        frames.append(f)
    return save("sky-traffic", frames, 70, out)


# ── 7: cyber-eye ─────────────────────────────────────────────────────────────
def cyber_eye(out):
    N = 40
    frames = []
    for t in range(N):
        f = F((6, 6, 14))
        open_k = 1.0
        if t in (30, 31, 32, 33):                             # blink
            open_k = (0.1, 0.0, 0.1, 0.5)[t - 30]
        look = int(4 * math.sin(t / N * 2 * math.pi))         # scanning left/right
        for y in range(H):
            for x in range(W):
                dx, dy = (x - 16) / 14, (y - 16) / (9 * max(0.05, open_k))
                if dx * dx + dy * dy <= 1 and open_k > 0.05:
                    f.set(x, y, (210, 220, 230))
                    # iris + rotating HUD ring
                    ix, iy = x - (16 + look), y - 16
                    d = math.hypot(ix, iy)
                    if d <= 7:
                        a = (math.atan2(iy, ix) + t * 0.3) % (2 * math.pi)
                        if d > 5.5:
                            f.set(x, y, (0, 230, 255) if int(a / (math.pi / 6)) % 2 else (0, 90, 140))
                        elif d > 2.4 + 0.6 * math.sin(t / 5):
                            f.set(x, y, mix((0, 120, 180), (0, 255, 220), d / 5.5))
                        else:
                            f.set(x, y, (5, 5, 10))
        f.set(16 + look - 2, 13, (255, 255, 255))             # highlight
        f.set(16 + look - 1, 13, (255, 255, 255))
        sy = (t * 2) % H                                      # scan line
        for x in range(W):
            f.blend(x, sy, (0, 255, 200), 0.25)
        for x in (1, 30):
            for y in (2, 29):
                f.set(x, y, (0, 160, 200))                    # HUD corners
        frames.append(f)
    return save("cyber-eye", frames, 80, out)


# ── 8: data-rain ─────────────────────────────────────────────────────────────
def data_rain(out):
    N = 32
    rnd = random.Random(13)
    cols = [(x, rnd.randrange(N), rnd.choice((1, 1, 2)), rnd.randrange(8, 18)) for x in range(0, W, 2)]
    cols += [(x, rnd.randrange(N), 1, rnd.randrange(5, 10)) for x in range(1, W, 4)]
    glyph = [[rnd.random() < 0.6 for _ in range(H * 2)] for _ in range(W)]
    frames = []
    for t in range(N):
        f = F((0, 4, 6))
        for x, ph, v, L in cols:
            head = (ph * v + t * v) % (H + L) if (H + L) % 1 == 0 else 0
            head = ((ph + t) * v * (H + 16) // N) % (H + 16)
            for k in range(L):
                y = head - k
                if 0 <= y < H and glyph[x][(y + t * (k % 2)) % (H * 2)]:
                    c = (210, 255, 230) if k == 0 else mix((0, 230, 160), (0, 40, 40), k / L)
                    f.set(x, y, c)
        frames.append(f)
    return save("data-rain", frames, 70, out)


# ── 9: rooftop-cat ───────────────────────────────────────────────────────────
def rooftop_cat(out):
    N = 40
    rnd = random.Random(17)
    base = F()
    base.sky((20, 6, 40), (90, 20, 90), 0, 24)
    for j in range(-3, 4):                                    # big moon
        for i in range(-3, 4):
            if i * i + j * j <= 10:
                base.set(23 + i, 7 + j, (255, 200, 230))
    base.glow(23, 7, (255, 150, 220), r=4, k=0.15)
    for x0, w, y in ((0, 5, 15), (5, 6, 11), (12, 4, 17), (16, 6, 13), (23, 4, 16), (27, 5, 12)):
        base.rect(x0, y, w, 24 - y, (40, 14, 60))
        for j in range(y + 1, 24, 2):
            for i in range(x0 + 1, x0 + w - 1, 2):
                if rnd.random() < 0.4:
                    base.set(i, j, rnd.choice(((0, 220, 255), (255, 60, 190))))
    base.rect(0, 24, W, 8, (10, 6, 16))                       # rooftop
    base.rect(0, 24, W, 1, (60, 30, 80))
    cat = [  # sitting cat silhouette, 9x9 (tail drawn separately)
        "..X...X..",
        "..XX.XX..",
        "..XXXXX..",
        "..XXXXX..",
        "...XXX...",
        "..XXXXX..",
        ".XXXXXXX.",
        ".XXXXXXX.",
        ".XXXXXXX.",
    ]
    frames = []
    for t in range(N):
        f = base.copy()
        cx, cy = 7, 15
        for j, row in enumerate(cat):
            for i, ch in enumerate(row):
                if ch == "X":
                    f.set(cx + i, cy + j, (4, 2, 8))
        sw = math.sin(t / N * 2 * math.pi * 2)                # tail swish
        for k in range(6):
            tx = cx + 8 + k // 2
            ty = cy + 8 - int(k * (0.6 + 0.5 * sw))
            f.set(tx, ty, (4, 2, 8))
        blink = t % 20 in (12, 13)
        if not blink:
            for ex in (cx + 3, cx + 5):
                f.set(ex, cy + 3, (180, 255, 120))
                f.glow(ex, cy + 3, (160, 255, 100), r=1, k=0.25)
        frames.append(f)
    return save("rooftop-cat", frames, 90, out)


# ── 10: vending ──────────────────────────────────────────────────────────────
def vending(out):
    N = 32
    rnd = random.Random(23)
    base = F((10, 8, 20))
    for y in range(H):                                        # alley walls
        for x in range(W):
            if x < 7 or x > 24:
                base.set(x, y, (20, 16, 32) if (x + y) % 7 else (26, 20, 40))
    base.rect(0, 26, W, 6, (16, 14, 28))                      # wet ground
    mx, my, mw, mh = 9, 6, 14, 20                             # machine
    base.rect(mx, my, mw, mh, (30, 140, 200))
    base.rect(mx + 1, my + 1, mw - 2, 12, (190, 240, 255))
    cans = ((255, 60, 80), (255, 210, 60), (80, 220, 120), (255, 120, 220), (90, 140, 255))
    for r in range(3):
        for c in range(4):
            base.rect(mx + 2 + c * 3, my + 2 + r * 4, 2, 3, cans[(r * 4 + c) % 5])
    base.rect(mx + 2, my + 15, 6, 2, (10, 30, 50))            # slot
    base.rect(mx + 10, my + 15, 2, 2, (255, 60, 80))          # button
    frames = []
    drops = [(rnd.randrange(W), rnd.randrange(N)) for _ in range(22)]
    for t in range(N):
        f = base.copy()
        flick = 0.85 + 0.15 * math.sin(t / N * 2 * math.pi * 4)
        for y in range(my - 3, my + mh + 3):                  # glow onto the alley
            for x in range(mx - 4, mx + mw + 4):
                if not (mx <= x < mx + mw and my <= y < my + mh):
                    d = max(mx - x, x - (mx + mw - 1), my - y, y - (my + mh - 1), 0)
                    f.blend(x, y, (80, 200, 255), 0.3 * flick * (1 - d / 5))
        for y in range(26, H):                                # reflection, rippling
            for x in range(mx, mx + mw):
                sx = x + (1 if (y + t) % 4 == 0 else 0)
                src = f.get(sx, my + (y - 26) * 2)
                f.blend(x, y, src, 0.45)
        for x0, p in drops:
            y = (p * H // N + t * 2) % (H + 2) - 1
            f.blend(x0, y, (170, 200, 255), 0.5)
            f.blend(x0, y + 1, (170, 200, 255), 0.25)
            if y >= 27 and (t + x0) % 5 == 0:
                f.blend(x0 - 1, 28, (170, 200, 255), 0.4); f.blend(x0 + 1, 28, (170, 200, 255), 0.4)
        frames.append(f)
    return save("vending", frames, 80, out)


# ── 11: snow-street (teal winter night: tower, lamp, wires, red light, snow) ──
def snow_street(out):
    N = 32
    rnd = random.Random(31)
    base = F()
    base.sky((10, 40, 54), (40, 112, 130), 0, 24)              # snowy sky glows, lighter near the ground
    # high-rise: darker than the sky, window grid, top dissolving into the snowfall
    for y in range(0, 23):
        for x in range(0, 12):
            c = (8, 30, 42)
            if x % 2 == 1 and y % 2 == 1 and 0 < x < 11:
                c = (16, 54, 68)                                # unlit window
                r = rnd.random()
                if r < 0.10: c = (110, 210, 225)                # cold lit window
                elif r < 0.16: c = (215, 165, 95)               # warm lit window
            haze = max(0.0, (6 - y) / 6)
            base.set(x, y, mix(c, base.get(x, y), haze * 0.7))
    base.rect(12, 2, 1, 21, (6, 24, 34))                        # shaded edge
    # trolleybus wires: thin, sagging diagonals
    for a, b in ((5, 9), (8, 13)):
        for x in range(W):
            y = a + (b - a) * x / W + 1.5 * math.sin(x / W * math.pi)
            base.blend(x, int(y), (6, 26, 36), 0.85)
    # shop row: lit window, red neon word, warm lamp far right
    base.rect(0, 21, W, 4, (6, 28, 38))
    base.rect(1, 22, 8, 2, (70, 210, 228))
    for x in range(1, 8):
        if x % 2 or x == 4:
            base.set(x, 20, (255, 70, 95))                      # neon "letters"
    base.glow(4, 20, (255, 70, 95), r=2, k=0.22)
    base.glow(5, 22, (90, 230, 245), r=2, k=0.2)
    base.set(29, 22, (255, 175, 95)); base.glow(29, 22, (255, 175, 95), r=2, k=0.35)
    # snowy ground with drifts
    for y in range(25, H):
        for x in range(W):
            base.set(x, y, mix((130, 205, 222), (215, 245, 252), (y - 25) / 6))
    for x in range(W):
        hgt = int(2 + 1.5 * math.sin(x / 3.3 + 1) + math.sin(x / 1.6))
        base.set(x, 31 - hgt, (240, 253, 255))
        base.set(x, 32 - hgt, (175, 228, 240))
    # two snowed-in cars: dark body, thick white cap, red tail light
    for cx in (15, 23):
        base.rect(cx, 23, 6, 2, (10, 40, 54))
        base.rect(cx + 1, 22, 4, 1, (230, 250, 255))
        base.rect(cx, 23, 6, 1, (230, 250, 255))
        base.set(cx, 24, (255, 70, 70))
    # lamp post with arm, traffic-light post with housing
    base.rect(9, 6, 1, 21, (3, 16, 24))
    base.rect(9, 5, 3, 1, (3, 16, 24))
    base.rect(21, 10, 1, 17, (3, 16, 24))
    base.rect(20, 15, 3, 5, (2, 12, 18))
    for x in (8, 9, 10, 20, 21, 22):
        base.set(x, 26, (235, 252, 255))
    flakes = [(rnd.randrange(W), rnd.randrange(H), rnd.choice((1, 1, 2)), rnd.random() < 0.2) for _ in range(46)]
    frames = []
    for t in range(N):
        f = base.copy()
        flick = 1.0 if t % 16 != 7 else 0.7
        for j in range(7, 27):                                  # light cone onto the snow
            half = (j - 6) // 3
            for i in range(-half, half + 1):
                f.blend(11 + i, j, (170, 245, 255), 0.22 * flick * (1 - (j - 7) / 24))
        f.glow(11, 6, (180, 250, 255), r=6, k=0.4 * flick)
        f.rect(11, 6, 2, 1, mix((70, 130, 140), (235, 255, 255), flick))
        f.set(21, 16, (255, 45, 55)); f.set(21, 18, (70, 20, 24))       # red on, amber off
        f.glow(21, 16, (255, 60, 70), r=2, k=0.35)
        for x0, y0, v, big in flakes:
            y = (y0 + t * v * H // N) % H
            x = (x0 + int(2 * math.sin((y0 + t) * 2 * math.pi / N))) % W
            lit = abs(x - 11) < 7 and 4 < y < 26
            c = (245, 255, 255) if lit else (185, 222, 232)
            f.blend(x, y, c, 0.95 if big else (0.75 if lit else 0.5))
        frames.append(f)
    return save("snow-street", frames, 90, out)

# ── 12: data-rain-sl (code rain with "SL" in the middle) ─────────────────────
SL = {
    "S": [".XXXXX.",
          "XX...XX",
          "XX.....",
          ".XXXX..",
          "..XXXX.",
          ".....XX",
          ".....XX",
          "XX...XX",
          ".XXXXX."],
    "L": ["XX.....",
          "XX.....",
          "XX.....",
          "XX.....",
          "XX.....",
          "XX.....",
          "XX.....",
          "XXXXXXX",
          "XXXXXXX"],
}


def data_rain_sl(out, word="SL"):
    N = 32
    rnd = random.Random(13)
    cols = [(x, rnd.randrange(N), rnd.choice((1, 1, 2)), rnd.randrange(8, 18)) for x in range(0, W, 2)]
    cols += [(x, rnd.randrange(N), 1, rnd.randrange(5, 10)) for x in range(1, W, 4)]
    glyph = [[rnd.random() < 0.6 for _ in range(H * 2)] for _ in range(W)]
    letter = set()                                              # letter pixels, centred
    gw = len(word) * 7 + (len(word) - 1) * 3
    ox, oy = (W - gw) // 2, (H - 9) // 2
    for k, ch in enumerate(word):
        for j, row in enumerate(SL[ch]):
            for i, c in enumerate(row):
                if c == "X":
                    letter.add((ox + k * 10 + i, oy + j))
    outline = {(x + dx, y + dy) for x, y in letter for dx in (-1, 0, 1) for dy in (-1, 0, 1)} - letter
    frames = []
    for t in range(N):
        rain = F((0, 4, 6))
        for x, ph, v, L in cols:
            head = ((ph + t) * v * (H + 16) // N) % (H + 16)
            for k in range(L):
                y = head - k
                if 0 <= y < H and glyph[x][(y + t * (k % 2)) % (H * 2)]:
                    rain.set(x, y, (210, 255, 230) if k == 0 else mix((0, 230, 160), (0, 40, 40), k / L))
        f = rain.copy()
        for p_ in outline:                                      # rain flows around the letters
            f.set(*p_, (0, 2, 3))
        pulse = 0.5 + 0.5 * math.sin(t / N * 2 * math.pi)
        glitch = t in (11, 12, 26)
        for x, y in letter:
            r = rain.get(x, y)
            lit = sum(r) > 300                                  # a drop is passing through
            base_c = mix((20, 175, 110), (90, 255, 175), pulse)   # bright, so the letters read over the rain
            c = (235, 255, 245) if lit else mix(base_c, r, 0.15)
            if glitch:                                          # chromatic split, shifted a pixel
                f.set(x + 1, y, (255, 40, 120))
                f.set(x - 1, y, (40, 220, 255))
                f.blend(x, y, c, 0.6)
            else:
                f.set(x, y, c)
        if not glitch:
            for x, y in letter:
                if (x + y + t) % 9 == 0:
                    f.glow(x, y, (80, 255, 170), r=1, k=0.2 * (0.4 + pulse))
        frames.append(f)
    return save("data-rain-" + word.lower(), frames, 70, out)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "gifs")
    os.makedirs(out, exist_ok=True)
    total = 0
    for fn in (panelka_night, panelka_snow, cyber_rain, synthwave, neon_open, sky_traffic, cyber_eye, data_rain, rooftop_cat, vending, snow_street, data_rain_sl):
        total += fn(out)
    print(f"total {total / 1024:.1f} KB")
