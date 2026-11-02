#!/usr/bin/env python3
"""Contact sheet of 32x32 GIFs: python3 contact_sheet.py out.png frame_index a.gif b.gif ... (5 per row)."""
import os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gif32
out, fi, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
S, G, PER = 8, 6, 5
imgs = []
for p in files:
    w, h, fr = gif32.read_gif(p)
    imgs.append(fr[min(fi, len(fr) - 1)][0] if fi >= 0 else fr[len(fr) // 2][0])
rows_n = (len(imgs) + PER - 1) // PER
Wd, Hd = PER * 32 * S + (PER - 1) * G, rows_n * 32 * S + (rows_n - 1) * G
canvas = [[(50, 50, 50)] * Wd for _ in range(Hd)]
for k, px in enumerate(imgs):
    ox, oy = (k % PER) * (32 * S + G), (k // PER) * (32 * S + G)
    for y in range(32 * S):
        for x in range(32 * S):
            canvas[oy + y][ox + x] = px[(y // S) * 32 + x // S] or (0, 0, 0)
raw = b"".join(b"\0" + b"".join(bytes(c) for c in row) for row in canvas)
c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", Wd, Hd, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))
