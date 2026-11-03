#!/usr/bin/env python3
"""Pixel icons in the spirit of Material Design Icons (the set Home Assistant
uses), drawn for the 32x32 panel. Generates firmware/src/icons_gen.h and a
preview sheet.

    python3 tools/make_icons.py [preview.png]

Icons are multi-frame, 4-bit indexed (palette below), 16x16 (weather and
notification icons) or 8x8 (mini weather icons for the clock). Motion that
isn't a shape change (shake, bounce, slide) is added by the firmware.
"""
import math, os, struct, sys, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_H = os.path.join(HERE, "..", "firmware", "src", "icons_gen.h")

PAL = [  # index: char, rgb
    (".", (0, 0, 0)),          # 0 transparent
    ("W", (238, 242, 255)),    # 1 white
    ("G", (150, 160, 178)),    # 2 grey
    ("D", (78, 86, 104)),      # 3 dark grey
    ("Y", (255, 206, 40)),     # 4 yellow
    ("O", (255, 140, 30)),     # 5 orange
    ("B", (50, 140, 255)),     # 6 blue
    ("C", (90, 220, 255)),     # 7 cyan
    ("R", (255, 64, 64)),      # 8 red
    ("g", (70, 215, 110)),     # 9 green
    ("P", (255, 95, 180)),     # 10 pink
    ("N", (176, 116, 64)),     # 11 brown
    ("L", (175, 212, 255)),    # 12 light blue
    ("K", (16, 18, 28)),       # 13 near black (details on light shapes)
    ("V", (170, 120, 255)),    # 14 violet
    ("A", (255, 228, 160)),    # 15 pale yellow (moon, light)
]
CI = {c: i for i, (c, _) in enumerate(PAL)}


class Grid:
    def __init__(self, n=16):
        self.n = n
        self.g = [[0] * n for _ in range(n)]

    def set(self, x, y, c):
        if 0 <= x < self.n and 0 <= y < self.n:
            self.g[y][x] = CI[c] if isinstance(c, str) else c

    def rect(self, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                self.set(i, j, c)

    def disc(self, cx, cy, r, c):
        for y in range(self.n):
            for x in range(self.n):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.set(x, y, c)

    def art(self, rows, ox=0, oy=0):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch != ".":
                    self.set(ox + i, oy + j, ch)

    def copy(self):
        g = Grid(self.n); g.g = [r[:] for r in self.g]; return g


# ── shared shapes ────────────────────────────────────────────────────────────
CLOUD = [               # 14 x 8, white with grey underside
    "......WWW.....",
    "....WWWWWW....",
    "...WWWWWWWW...",
    ".WWWWWWWWWWWW.",
    "WWWWWWWWWWWWWW",
    "WWWWWWWWWWWWWW",
    "GGGGGGGGGGGGGG",
    ".GGGGGGGGGGGG.",
]
CLOUD_DARK = [r.replace("W", "G").replace("G", "D", 0) if False else r.replace("W", "G") for r in CLOUD]
CLOUD_DARK = [r.replace("G", "#").replace("#", "G") for r in CLOUD_DARK]
CLOUD_DARK = ["".join("D" if (ch == "G" and j >= 6) else ch for ch in r) for j, r in enumerate(CLOUD_DARK)]


def sun(g, cx, cy, r, long_rays, rays=True):
    g.disc(cx, cy, r, "Y")
    if not rays:
        return
    L = int(r) + (3 if long_rays else 2)
    for k in range(8):
        a = k * math.pi / 4
        for d in range(int(r) + 2, L + 1):
            x, y = cx + math.cos(a) * d, cy + math.sin(a) * d
            g.set(int(round(x)), int(round(y)), "O" if k % 2 else "Y")


def cloud(g, ox, oy, dark=False):
    g.art(CLOUD_DARK if dark else CLOUD, ox, oy)


# ── weather (16x16) ──────────────────────────────────────────────────────────
def w_sunny():
    out = []
    for long_rays in (False, True):
        g = Grid(); sun(g, 7.5, 7.5, 3.2, long_rays); out.append(g)
    return out, 300


def w_night():
    out = []
    stars = [((12, 3), (2, 11)), ((13, 9), (3, 3))]
    for k in range(2):
        g = Grid()
        g.disc(7, 8, 5.2, "A")
        g.disc(10, 6, 4.6, 0)                                  # bite -> crescent
        for x, y in stars[k]:
            g.set(x, y, "W"); g.set(x - 1, y, "L"); g.set(x + 1, y, "L"); g.set(x, y - 1, "L"); g.set(x, y + 1, "L")
        out.append(g)
    return out, 500


def w_partly():
    out = []
    for long_rays in (False, True):
        g = Grid(); sun(g, 10.5, 5, 2.6, long_rays); cloud(g, 0, 7); out.append(g)
    return out, 350


def w_cloudy():
    out = []
    for dx in (0, 1, 2, 1):
        g = Grid(); cloud(g, 2 + dx, 2, dark=True); cloud(g, 0, 7); out.append(g)
    return out, 300


def drops(g, frame, n, color="B", y0=10, length=2, flakes=False):
    xs = [2, 5, 8, 11, 14][:n] if n > 3 else [3, 7, 11]
    for i, x in enumerate(xs):
        y = y0 + (frame + i) % 3 * 2
        if flakes:
            g.set(x, y, "W"); g.set(x - 1, y, "L"); g.set(x + 1, y, "L"); g.set(x, y - 1, "L"); g.set(x, y + 1, "L")
        else:
            for k in range(length):
                g.set(x - (k // 2), y + k, color)


def w_rain(n=3, flakes=False, length=2):
    def f():
        out = []
        for fr in range(3):
            g = Grid(); cloud(g, 1, 1, dark=not flakes); drops(g, fr, n, flakes=flakes, length=length); out.append(g)
        return out, 160
    return f


def w_sleet():
    out = []
    for fr in range(3):
        g = Grid(); cloud(g, 1, 1, dark=True)
        drops(g, fr, 3)
        for x, y in ((5, 11 + fr % 3 * 2), (12, 10 + (fr + 1) % 3 * 2)):
            g.set(x, y, "W")
        out.append(g)
    return out, 180


BOLT = ["...YY",
        "..YY.",
        ".YYYY",
        "...Y.",
        "..Y..",
        ".Y..."]


def w_storm(rain=False):
    def f():
        out = []
        for fr in range(4):
            g = Grid(); cloud(g, 1, 1, dark=True)
            if fr != 3:
                g.art(BOLT, 5, 9) if fr != 1 else g.art([r.replace("Y", "W") for r in BOLT], 5, 9)
            if rain:
                for i, x in enumerate((3, 12)):
                    y = 10 + (fr + i) % 3 * 2
                    g.set(x, y, "B"); g.set(x, y + 1, "B")
            out.append(g)
        return out, 140
    return f


def w_fog():
    out = []
    for fr in range(2):
        g = Grid(); cloud(g, 1, 0, dark=True)
        for k, y in enumerate((9, 11, 13, 15)):
            off = (k + fr) % 2
            g.rect(1 + off * 2, y, 12, 1, "G" if k % 2 else "W")
        out.append(g)
    return out, 450


def w_wind():
    out = []
    for fr in range(4):
        g = Grid()
        for k, (y, L) in enumerate(((4, 11), (8, 14), (12, 9))):
            x0 = (fr + k) % 4 - 1
            g.rect(x0, y, L, 1, "C" if k != 1 else "L")
            g.set(x0 + L, y - 1, "C" if k != 1 else "L")          # curl at the end
            g.set(x0 + L + 1, y - 2, "C" if k != 1 else "L")
        out.append(g)
    return out, 160


ALERT = [".......Y........",
         "......YYY.......",
         "......YYY.......",
         ".....YYKYY......",
         ".....YYKYY......",
         "....YYYKYYY.....",
         "....YYYKYYY.....",
         "...YYYYKYYYY....",
         "...YYYYKYYYY....",
         "..YYYYYYYYYYY...",
         "..YYYYYKYYYYY...",
         ".YYYYYYYYYYYYY..",
         ".YYYYYYYYYYYYY.."]


def w_alert():
    out = []
    for fr in range(2):
        g = Grid(); g.art(ALERT if fr == 0 else [r.replace("Y", "O") for r in ALERT], 1, 2); out.append(g)
    return out, 400


# ── notifications (16x16) ────────────────────────────────────────────────────
BELL = ["......YY......",
        ".....YYYY.....",
        "....YYYYYY....",
        "...YYYYYYYY...",
        "...YYYYYYYY...",
        "...YYYYYYYY...",
        "...YYYYYYYY...",
        "..YYYYYYYYYY..",
        ".YYYYYYYYYYYY.",
        "OOOOOOOOOOOOOO",
        "......OO......"]


def n_bell():
    out = []
    for fr, (dx, waves) in enumerate(((-1, 0), (0, 1), (1, 0), (0, 1))):
        g = Grid()
        g.set(7 + dx, 1, "O"); g.set(8 + dx, 1, "O")
        rows = BELL
        for j, row in enumerate(rows):                         # swing: top shifts less than the rim
            sh = dx if j > 6 else (dx if j > 3 and fr % 2 == 0 else 0)
            g.art([row], 1 + sh, 2 + j)
        g.set(7 - dx, 14, "O"); g.set(8 - dx, 14, "O")         # clapper swings the other way
        if waves:
            for x, y in ((0, 5), (0, 6), (1, 4), (1, 7), (15, 5), (15, 6), (14, 4), (14, 7)):
                g.set(x, y, "W")
        out.append(g)
    return out, 110


def n_door(closing=False):
    out = []
    steps = (6, 6, 3, 0, 0, 0) if closing else (0, 3, 6, 6)
    for fr, open_w in enumerate(steps):
        g = Grid()
        g.rect(3, 1, 10, 15, "D")                              # frame
        g.rect(4, 2, 8, 14, "A" if open_w else "N")            # light inside / closed door
        if open_w:
            g.rect(4 + open_w, 2, 8 - open_w, 14, "N")         # door swinging in
            g.rect(4, 15, open_w + 2, 1, "Y")                  # light spills on the floor
        knob_x = 10 if not open_w else min(11, 4 + open_w + 1)
        g.set(knob_x, 9, "Y")
        if closing and fr >= 4:                                # shut: a green "locked" tick
            for x, y in ((12, 13), (13, 14), (14, 13), (15, 12)):
                g.set(x, y, "g")
        out.append(g)
    return out, 250


# ── mini weather (8x8) for the clock ─────────────────────────────────────────
def m(rows_list, ms):
    out = []
    for rows in rows_list:
        g = Grid(8); g.art(rows); out.append(g)
    return out, ms


MINI = {
    "m-sunny": lambda: m([["..O..O..", "...YY...", "O.YYYY.O", ".YYYYYY.", ".YYYYYY.", "O.YYYY.O", "...YY...", "..O..O.."],
                          ["........", "...YY...", "..YYYY..", ".YYYYYY.", ".YYYYYY.", "..YYYY..", "...YY...", "........"]], 500),
    "m-night": lambda: m([["..AAA...", ".AAA....", "AAA...W.", "AAA.....", "AAA.....", ".AAA....", "..AAAA..", "........"],
                          ["..AAA...", ".AAA..L.", "AAA.....", "AAA.....", "AAA...W.", ".AAA....", "..AAAA..", "........"]], 600),
    "m-partly": lambda: m([[".....Y.Y", "......YY", "..WW..YY", ".WWWW...", "WWWWWW..", "WWWWWWW.", "GGGGGGG.", "........"],
                           [".....Y..", "......YY", "..WW.YYY", ".WWWW...", "WWWWWW..", "WWWWWWW.", "GGGGGGG.", "........"]], 500),
    "m-cloudy": lambda: m([["........", "..WWW...", ".WWWWW..", "WWWWWWW.", "WWWWWWWW", "GGGGGGGG", "........", "........"],
                           ["........", "...WWW..", "..WWWWW.", ".WWWWWWW", "WWWWWWWW", "GGGGGGGG", "........", "........"]], 600),
    "m-rain": lambda: m([["..WWW...", ".WWWWW..", "WWWWWWW.", "GGGGGGG.", ".B..B...", "B..B..B.", "..B..B..", "........"],
                         ["..WWW...", ".WWWWW..", "WWWWWWW.", "GGGGGGG.", "B..B..B.", "..B..B..", ".B..B...", "........"]], 200),
    "m-snow": lambda: m([["..WWW...", ".WWWWW..", "WWWWWWW.", "GGGGGGG.", ".W...W..", "...W....", ".W...W..", "........"],
                         ["..WWW...", ".WWWWW..", "WWWWWWW.", "GGGGGGG.", "...W....", ".W...W..", "...W...W", "........"]], 300),
    "m-storm": lambda: m([["..GGG...", ".GGGGG..", "GGGGGGG.", "DDDDDDD.", "...YY...", "..YY....", "...Y....", "..Y....."],
                          ["..GGG...", ".GGGGG..", "GGGGGGG.", "DDDDDDD.", "........", "........", "........", "........"]], 250),
    "m-fog": lambda: m([["........", "WWWWWW..", "........", "..GGGGGG", "........", "WWWWWW..", "........", "..GGGGGG"],
                        ["........", "..WWWWWW", "........", "GGGGGG..", "........", "..WWWWWW", "........", "GGGGGG.."]], 500),
    "m-wind": lambda: m([["........", "CCCCC...", ".....C..", "LLLLLLL.", "........", "CCCC....", "....C...", "........"],
                         ["........", ".CCCCC..", "......C.", "LLLLLLLL", "........", ".CCCC...", ".....C..", "........"]], 250),
}

ICONS = {
    # weather (HA condition names)
    "sunny": w_sunny, "clear-night": w_night, "partlycloudy": w_partly, "cloudy": w_cloudy,
    "rainy": w_rain(3), "pouring": w_rain(5, length=3), "snowy": w_rain(3, flakes=True),
    "snowy-rainy": w_sleet, "hail": w_sleet, "lightning": w_storm(), "lightning-rainy": w_storm(True),
    "fog": w_fog, "windy": w_wind, "windy-variant": w_wind, "exceptional": w_alert,
    # notifications (doorbell and door only)
    "doorbell": n_bell, "door-open": n_door, "door-closed": lambda: n_door(closing=True),
}


def build():
    icons = {}
    for name, fn in list(ICONS.items()) + list(MINI.items()):
        frames, ms = fn()
        icons[name] = (frames, ms)
    return icons


def write_header(icons):
    lines = ["// Generated by tools/make_icons.py, do not edit. Pixel icons in the spirit of",
             "// Material Design Icons, 4-bit indexed (two pixels per byte, high nibble first).",
             "#pragma once", "#include <stdint.h>", "",
             "static const uint8_t ICON_PAL[16][3] = {" + ", ".join("{%d,%d,%d}" % c for _, c in PAL) + "};", ""]
    entries = []
    for name, (frames, ms) in icons.items():
        n = frames[0].n
        data = []
        for g in frames:
            for row in g.g:
                for i in range(0, n, 2):
                    data.append((row[i] << 4) | row[i + 1])
        cname = "ICON_" + name.upper().replace("-", "_")
        lines.append(f"static const uint8_t {cname}[] = {{" + ",".join(str(b) for b in data) + "};")
        entries.append(f'    {{"{name}", {n}, {len(frames)}, {ms}, {cname}}},')
    lines += ["", "struct IconDef { const char* name; uint8_t size, frames; uint16_t frame_ms; const uint8_t* data; };",
              "static const IconDef ICONS[] = {"] + entries + ["};",
              f"static const int ICON_COUNT = {len(entries)};", ""]
    open(OUT_H, "w").write("\n".join(lines))
    return sum(len(f) * f[0].n * f[0].n // 2 for f, _ in icons.values())


def preview(icons, path):
    S, G, per = 6, 4, 10
    tiles = []
    for name, (frames, _) in icons.items():
        for g in frames[:4]:
            tiles.append(g)
    cell = 16 * S
    rows_n = (len(tiles) + per - 1) // per
    Wd, Hd = per * (cell + G), rows_n * (cell + G)
    img = [[(40, 40, 46)] * Wd for _ in range(Hd)]
    for k, g in enumerate(tiles):
        ox, oy = (k % per) * (cell + G), (k // per) * (cell + G)
        sc = cell // g.n
        for y in range(cell):
            for x in range(cell):
                v = g.g[y // sc][x // sc]
                img[oy + y][ox + x] = PAL[v][1] if v else (8, 8, 12)
    raw = b"".join(b"\0" + b"".join(bytes(c) for c in r) for r in img)
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", Wd, Hd, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))


if __name__ == "__main__":
    icons = build()
    size = write_header(icons)
    print(f"{len(icons)} icons, {sum(len(f) for f, _ in icons.values())} frames, {size / 1024:.1f} KB -> {os.path.relpath(OUT_H)}")
    if len(sys.argv) > 1:
        preview(icons, sys.argv[1]); print("preview:", sys.argv[1])
