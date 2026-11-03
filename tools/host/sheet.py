import sys, struct, zlib
# sheet.py frames.bin out.png <ms,ms,...> [per row]: a contact sheet of frames
data = open(sys.argv[1], "rb").read()
FR = 32 * 32 * 3
times = [int(x) for x in sys.argv[3].split(",")]
S, G, per = 8, 6, int(sys.argv[4]) if len(sys.argv) > 4 else 6
cell = 32 * S
rows = (len(times) + per - 1) // per
W, H = per * (cell + G), rows * (cell + G)
img = bytearray(b"\x1e" * (W * H * 3))
for k, t in enumerate(times):
    fr = data[(t // 40) * FR:(t // 40 + 1) * FR]
    ox, oy = (k % per) * (cell + G), (k // per) * (cell + G)
    for y in range(32):
        for x in range(32):
            r, g, b = fr[(y * 32 + x) * 3:(y * 32 + x) * 3 + 3]
            for j in range(1, S - 1):
                for i in range(1, S - 1):
                    o = ((oy + y * S + j) * W + ox + x * S + i) * 3
                    img[o:o + 3] = bytes((r, g, b)) if (r | g | b) else b"\x08\x08\x08"
raw = b"".join(b"\0" + bytes(img[y * W * 3:(y + 1) * W * 3]) for y in range(H))
c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[2], "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))
