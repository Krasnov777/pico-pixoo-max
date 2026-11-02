import csv, sys, zlib, struct
src, out = sys.argv[1], sys.argv[2]; scale = 12
rows = list(csv.reader(open(src))); h = rows[0]
cs, ck, d = (h.index(x) for x in ("FFC8_P11", "FFC9_P10", "FFC10_P9"))
S = [(int(r[cs]), int(r[ck]), int(r[d])) for r in rows[1:]]
pkts, i = [], 1
while i < len(S):
    if S[i-1][0] == 1 and S[i][0] == 0:
        j, bits = i, []
        while j < len(S) and S[j][0] == 0:
            if j > i and S[j-1][1] == 0 and S[j][1] == 1: bits.append(S[j][2])
            j += 1
        pkts.append(bytes(sum(b << (7-t) for t, b in enumerate(bits[x:x+8])) for x in range(0, len(bits)//8*8, 8))); i = j
    i += 1
fb = bytearray(b'\x40\x00\x40' * 1024)  # magenta-ish = missing
for p in pkts:
    ln = p[1] | p[2] << 8 if len(p) > 9 else 0; off = p[7] | p[8] << 8 if len(p) > 9 else 0; n = ln + 1 - 6
    if len(p) < 10 or p[0] != 0xAA or len(p) <= 9 + n or p[9+n] != 0xBB or off + n > 3072:
        print(f"SKIP damaged packet ({len(p)} bytes, head {p[:9].hex(' ')})"); continue
    data = p[9:9+n]
    print(f"pkt hdr={p[3:7].hex(' ')} off={off} len={ln} data={len(data)}")
    fb[off:off+len(data)] = data
def png(path, w, h, rgb):
    raw = b"".join(b"\0" + bytes(rgb[y*w*3:(y+1)*w*3]) for y in range(h))
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))
big = bytearray()
for y in range(32*scale):
    for x in range(32*scale):
        k = ((y//scale)*32 + x//scale)*3; big += fb[k:k+3]
png(out, 32*scale, 32*scale, big)
open(out.replace(".png", ".rgb"), "wb").write(fb)
print("saved", out)
