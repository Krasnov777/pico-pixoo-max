#!/usr/bin/env python3
"""Generate the starter 32x32 GIFs in ../gifs/ (original animations, MIT like the rest).

    python3 tools/make_starter_gifs.py

No dependencies: includes a tiny GIF89a encoder. It uses "uncompressed" LZW
(a clear code before the table would grow), which every decoder accepts.
"""
import math, os, random, struct

W = H = 32
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "gifs")


# ── tiny GIF encoder ──────────────────────────────────────────────────────────
def lzw_uncompressed(indices, m):
    clear, eoi, width = 1 << m, (1 << m) + 1, m + 1
    codes, run = [clear], 0
    for i in indices:
        codes.append(i)
        run += 1
        if run == (1 << m) - 2:          # clear before the decoder's table would widen the codes
            codes.append(clear)
            run = 0
    codes.append(eoi)
    out, acc, nbits = bytearray(), 0, 0
    for c in codes:
        acc |= c << nbits
        nbits += width
        while nbits >= 8:
            out.append(acc & 0xFF); acc >>= 8; nbits -= 8
    if nbits:
        out.append(acc & 0xFF)
    return bytes(out)


def write_gif(path, frames, palette, delay_ms):
    """frames: list of W*H palette-index lists; palette: list of (r,g,b)."""
    n = max(1, math.ceil(math.log2(max(2, len(palette)))))
    pal = list(palette) + [(0, 0, 0)] * ((1 << n) - len(palette))
    m = max(2, n)
    g = bytearray(b"GIF89a")
    g += struct.pack("<HHBBB", W, H, 0x80 | (n - 1), 0, 0)
    for r, gg, b in pal:
        g += bytes((r, gg, b))
    g += b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00"           # loop forever
    for f in frames:
        g += b"\x21\xF9\x04" + struct.pack("<BHBB", 0x04, max(2, delay_ms // 10), 0, 0)  # keep previous, no transparency
        g += b"\x2C" + struct.pack("<HHHHB", 0, 0, W, H, 0)
        data = lzw_uncompressed(f, m)
        g.append(m)
        for i in range(0, len(data), 255):
            blk = data[i:i + 255]
            g.append(len(blk)); g += blk
        g.append(0)
    g.append(0x3B)
    with open(path, "wb") as fh:
        fh.write(g)
    return len(g)


class Pal:
    """Collects colours into a palette while frames are drawn."""
    def __init__(self):
        self.cols, self.idx = [], {}
    def __call__(self, c):
        if c not in self.idx:
            assert len(self.cols) < 256, "palette full"
            self.idx[c] = len(self.cols); self.cols.append(c)
        return self.idx[c]


def blank(p, c=(0, 0, 0)):
    return [p(c)] * (W * H)


# ── animations ────────────────────────────────────────────────────────────────
def fire():
    """Classic cellular fire: heat rises, cools and drifts."""
    random.seed(7)
    p = Pal()
    ramp = []
    for i in range(36):
        t = i / 35
        r = min(255, int(255 * min(1, t * 2.2)))
        gg = min(255, int(255 * max(0, t * 1.8 - 0.55)))
        b = min(255, int(255 * max(0, t * 3 - 2.2)))
        ramp.append(p((r, gg, b)))
    heat = [[0] * W for _ in range(H)]
    frames = []
    for step in range(60):
        for x in range(W):
            heat[H - 1][x] = 35 if random.random() < 0.85 else 20
        for y in range(H - 1):
            for x in range(W):
                src = heat[y + 1][(x + random.choice((-1, 0, 0, 1))) % W]
                heat[y][x] = max(0, src - random.choice((0, 1, 2, 2, 3)))
        if step >= 30:                     # skip the warm-up
            frames.append([ramp[heat[y][x]] for y in range(H) for x in range(W)])
    return frames, p.cols, 60


def heart():
    """A pixel heart that beats (two quick pulses, a pause)."""
    p = Pal()
    shape = [
        ".XX...XX.",
        "XXXX.XXXX",
        "XXXXXXXXX",
        "XXXXXXXXX",
        ".XXXXXXX.",
        "..XXXXX..",
        "...XXX...",
        "....X....",
    ]
    scales = [2, 3, 2, 3, 2, 2, 2, 2]
    frames = []
    for s in scales:
        f = blank(p)
        w, h = len(shape[0]) * s, len(shape) * s
        ox, oy = (W - w) // 2, (H - h) // 2
        for j, row in enumerate(shape):
            for i, ch in enumerate(row):
                if ch != "X":
                    continue
                col = (255, 40, 70) if not (j == 1 and i in (1, 6)) else (255, 170, 190)   # highlight
                for dy in range(s):
                    for dx in range(s):
                        f[(oy + j * s + dy) * W + ox + i * s + dx] = p(col)
        frames.append(f)
    return frames, p.cols, 110


def blob():
    """A green slime that bounces, squashes and blinks."""
    p = Pal()
    frames = []
    seq = [0, 1, 3, 6, 8, 9, 8, 6, 3, 1, 0, 0]          # jump height per frame
    for k, hgt in enumerate(seq):
        f = blank(p)
        squash = 1 if hgt == 0 and k in (0, 11) else 0
        rx, ry = 9 + squash, 7 - squash
        cx, base = 16, 29 - hgt
        cy = base - ry
        for y in range(H):
            for x in range(W):
                dx, dy = (x - cx) / rx, (y - cy) / ry
                if dx * dx + dy * dy <= 1 and y <= base:
                    shade = (60, 220, 90) if dy > -0.4 else (140, 255, 150)
                    f[y * W + x] = p(shade)
        blink = k in (5, 6)
        for ex in (cx - 4, cx + 3):
            ey = cy - 1
            if blink:
                f[ey * W + ex] = f[ey * W + ex + 1] = p((10, 40, 20))
            else:
                for dy in (0, 1):
                    f[(ey + dy) * W + ex] = f[(ey + dy) * W + ex + 1] = p((255, 255, 255))
                f[(ey + 1) * W + ex + 1] = p((10, 30, 20))
        for x in range(cx - 7, cx + 8):                 # shadow
            if 0 <= x < W:
                f[31 * W + x] = p((30, 30, 30) if hgt else (10, 60, 25))
        frames.append(f)
    return frames, p.cols, 80


def plasma():
    """Rainbow plasma, 64 colours."""
    p = Pal()
    ramp = []
    for i in range(64):
        h = i / 64
        r = int(127 + 127 * math.sin(2 * math.pi * h))
        g = int(127 + 127 * math.sin(2 * math.pi * (h + 1 / 3)))
        b = int(127 + 127 * math.sin(2 * math.pi * (h + 2 / 3)))
        ramp.append(p((r, g, b)))
    frames = []
    for t in range(24):
        a = t / 24 * 2 * math.pi
        f = []
        for y in range(H):
            for x in range(W):
                v = (math.sin(x / 5 + a) + math.sin((y + x) / 7 - a) + math.sin(math.hypot(x - 16, y - 16) / 4 + 2 * a)) / 3
                f.append(ramp[int((v + 1) / 2 * 63) % 64])
        frames.append(f)
    return frames, p.cols, 70


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (("fire", fire), ("heart", heart), ("blob", blob), ("plasma", plasma)):
        frames, pal, delay = fn()
        size = write_gif(os.path.join(OUT, name + ".gif"), frames, pal, delay)
        print(f"{name}.gif: {len(frames)} frames, {len(pal)} colours, {size} bytes")
