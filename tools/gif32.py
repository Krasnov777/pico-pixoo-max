#!/usr/bin/env python3
"""Convert any animated GIF into a 32x32 GIF for the panel: crop a square, scale, re-encode.

    python3 tools/gif32.py in.gif --info                      # size, frames, duration
    python3 tools/gif32.py in.gif --preview p.png             # first frame, with a 32-px grid, to pick a crop
    python3 tools/gif32.py in.gif out.gif                      # centre square, area-average scaling
    python3 tools/gif32.py in.gif out.gif --crop 120,40,96     # square at x=120,y=40, 96 px wide
    python3 tools/gif32.py in.gif out.gif --nearest            # nearest pixel (crisp pixel art at exact multiples)
    python3 tools/gif32.py in.gif out.gif --max-frames 40      # thin out long animations (delays are merged)

No dependencies. Handles global/local palettes, transparency, interlacing and
frame disposal; output is real LZW-compressed GIF89a that loops forever.
"""
import argparse, struct, sys, zlib

N = 32


# ── decoding ──────────────────────────────────────────────────────────────────
def lzw_decode(data, m, count):
    clear, eoi = 1 << m, (1 << m) + 1
    width, nxt = m + 1, eoi + 1
    table = {i: bytes([i]) for i in range(clear)}
    out, prev, bits, nb, pos = bytearray(), None, 0, 0, 0
    while len(out) < count:
        while nb < width:
            if pos >= len(data):
                return bytes(out) + bytes(count - len(out))
            bits |= data[pos] << nb; nb += 8; pos += 1
        c = bits & ((1 << width) - 1); bits >>= width; nb -= width
        if c == clear:
            table = {i: bytes([i]) for i in range(clear)}; width, nxt, prev = m + 1, eoi + 1, None
            continue
        if c == eoi:
            break
        if c in table:
            e = table[c]
            if prev is not None and nxt < 4096:
                table[nxt] = table[prev] + e[:1]; nxt += 1
        elif prev is not None:
            e = table[prev] + table[prev][:1]
            table[nxt] = e; nxt += 1
        else:
            raise ValueError("corrupt LZW stream")
        out += e
        prev = c
        if nxt == (1 << width) and width < 12:
            width += 1
    return bytes(out[:count]) + bytes(max(0, count - len(out)))


def read_gif(path):
    d = open(path, "rb").read()
    if d[:4] != b"GIF8":
        raise SystemExit(f"{path}: not a GIF")
    w, h, flags, bg, _ = struct.unpack("<HHBBB", d[6:13])
    i, gpal = 13, None
    if flags & 0x80:
        n = 2 << (flags & 7); gpal = [tuple(d[i + k * 3:i + k * 3 + 3]) for k in range(n)]; i += 3 * n
    canvas = [None] * (w * h)               # None = transparent
    frames, gce = [], (0, 0, None)           # (disposal, delay_ms, transparent index)
    while i < len(d):
        b = d[i]
        if b == 0x3B:
            break
        if b == 0x21:
            label = d[i + 1]; i += 2
            if label == 0xF9:
                packed, delay, ti = struct.unpack("<BHB", d[i + 1:i + 5])
                gce = ((packed >> 2) & 7, delay * 10, ti if packed & 1 else None)
            while d[i]:
                i += d[i] + 1
            i += 1
            continue
        if b != 0x2C:
            raise SystemExit(f"{path}: unexpected block 0x{b:02x}")
        fx, fy, fw, fh, fl = struct.unpack("<HHHHB", d[i + 1:i + 10]); i += 10
        pal = gpal
        if fl & 0x80:
            n = 2 << (fl & 7); pal = [tuple(d[i + k * 3:i + k * 3 + 3]) for k in range(n)]; i += 3 * n
        m = d[i]; i += 1
        data = bytearray()
        while d[i]:
            data += d[i + 1:i + 1 + d[i]]; i += d[i] + 1
        i += 1
        idx = lzw_decode(bytes(data), m, fw * fh)
        rows = list(range(fh))
        if fl & 0x40:                        # interlaced row order
            rows = list(range(0, fh, 8)) + list(range(4, fh, 8)) + list(range(2, fh, 4)) + list(range(1, fh, 2))
        disposal, delay, ti = gce
        before = canvas[:] if disposal == 3 else None
        for r, y in enumerate(rows):
            for x in range(fw):
                k = idx[r * fw + x]
                if k == ti or not (0 <= fx + x < w and 0 <= fy + y < h):
                    continue
                canvas[(fy + y) * w + fx + x] = pal[k] if pal and k < len(pal) else (0, 0, 0)
        frames.append((canvas[:], delay if delay >= 20 else 100))
        if disposal == 2:
            for y in range(fy, min(h, fy + fh)):
                for x in range(fx, min(w, fx + fw)):
                    canvas[y * w + x] = None
        elif disposal == 3:
            canvas = before
        gce = (0, 0, None)
    return w, h, frames


# ── scaling, palette ──────────────────────────────────────────────────────────
def scale(px, w, crop, nearest):
    cx, cy, cs = crop
    out = []
    for oy in range(N):
        for ox in range(N):
            if nearest:
                sx, sy = cx + (ox * cs + cs // 2) // N, cy + (oy * cs + cs // 2) // N
                c = px[sy * w + sx]
                out.append(c or (0, 0, 0))
                continue
            x0, x1 = cx + ox * cs // N, cx + max(ox * cs // N + 1, (ox + 1) * cs // N)
            y0, y1 = cy + oy * cs // N, cy + max(oy * cs // N + 1, (oy + 1) * cs // N)
            r = g = b = n = 0
            for y in range(y0, y1):
                for x in range(x0, x1):
                    c = px[y * w + x] or (0, 0, 0)
                    r += c[0]; g += c[1]; b += c[2]; n += 1
            out.append((r // n, g // n, b // n))
    return out


def median_cut(colors, k):
    """colors: dict colour->count. Returns a palette of <= k colours."""
    boxes = [list(colors.items())]
    while len(boxes) < k:
        boxes.sort(key=lambda bx: max(max(c[0][i] for c in bx) - min(c[0][i] for c in bx) for i in range(3)) if len(bx) > 1 else -1)
        bx = boxes.pop()
        if len(bx) < 2:
            boxes.append(bx); break
        ch = max(range(3), key=lambda i: max(c[0][i] for c in bx) - min(c[0][i] for c in bx))
        bx.sort(key=lambda c: c[0][ch])
        tot, acc, cut = sum(c[1] for c in bx), 0, 1
        for j, c in enumerate(bx):
            acc += c[1]
            if acc >= tot / 2:
                cut = max(1, min(len(bx) - 1, j)); break
        boxes += [bx[:cut], bx[cut:]]
    pal = []
    for bx in boxes:
        t = sum(c[1] for c in bx)
        pal.append(tuple(sum(c[0][i] * c[1] for c in bx) // t for i in range(3)))
    return pal


# ── encoding (real LZW, gif.js-style code-width handling) ─────────────────────
def lzw_encode(px, m):
    clear, eoi = 1 << m, (1 << m) + 1
    st = {"nbits": m + 1, "maxcode": (1 << (m + 1)) - 1, "free": clear + 2, "clr": False, "acc": 0, "nb": 0}
    out = bytearray()

    def emit(code):
        st["acc"] |= code << st["nb"]; st["nb"] += st["nbits"]
        while st["nb"] >= 8:
            out.append(st["acc"] & 0xFF); st["acc"] >>= 8; st["nb"] -= 8
        if st["clr"]:
            st["nbits"], st["clr"] = m + 1, False
            st["maxcode"] = (1 << st["nbits"]) - 1
        elif st["free"] > st["maxcode"]:
            st["nbits"] += 1
            st["maxcode"] = 4096 if st["nbits"] == 12 else (1 << st["nbits"]) - 1

    table = {}
    emit(clear)
    ent = px[0]
    for c in px[1:]:
        key = (ent, c)
        if key in table:
            ent = table[key]; continue
        emit(ent)
        ent = c
        if st["free"] < 4096:
            table[key] = st["free"]; st["free"] += 1
        else:
            table.clear(); st["free"] = clear + 2; st["clr"] = True; emit(clear)
    emit(ent)
    emit(eoi)
    if st["nb"]:
        out.append(st["acc"] & 0xFF)
    return bytes(out)


def write_gif(path, frames, pal, diff=False):
    """frames: [(indices, delay_ms)]. diff=True stores each frame after the first
    as only the rectangle that changed (disposal "keep"), which makes mostly-still
    animations several times smaller. The firmware's decoder draws sub-frames
    over the previous picture, so it plays them as usual."""
    n = max(1, (len(pal) - 1).bit_length())
    pal = pal + [(0, 0, 0)] * ((1 << n) - len(pal))
    m = max(2, n)
    g = bytearray(b"GIF89a") + struct.pack("<HHBBB", N, N, 0x80 | (n - 1), 0, 0)
    for c in pal:
        g += bytes(c)
    g += b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00"
    prev = None
    for idx, delay in frames:
        x0, y0, x1, y1 = 0, 0, N, N
        if diff and prev is not None:
            ch = [i for i in range(N * N) if idx[i] != prev[i]] or [0]
            xs, ys = [i % N for i in ch], [i // N for i in ch]
            x0, y0, x1, y1 = min(xs), min(ys), max(xs) + 1, max(ys) + 1
        prev = idx
        g += b"\x21\xF9\x04" + struct.pack("<BHBB", 0x04, max(2, round(delay / 10)), 0, 0)
        g += b"\x2C" + struct.pack("<HHHHB", x0, y0, x1 - x0, y1 - y0, 0)
        data = lzw_encode([idx[y * N + x] for y in range(y0, y1) for x in range(x0, x1)], m)
        g.append(m)
        for i in range(0, len(data), 255):
            g.append(len(data[i:i + 255])); g += data[i:i + 255]
        g.append(0)
    g.append(0x3B)
    open(path, "wb").write(g)
    return len(g)


def png(path, w, h, px, s):
    raw = b"".join(b"\0" + b"".join(bytes(px[(y // s) * w + x // s] or (0, 0, 0)) for x in range(w * s)) for y in range(h * s))
    c = lambda t, dd: struct.pack(">I", len(dd)) + t + dd + struct.pack(">I", zlib.crc32(t + dd))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w * s, h * s, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))


def main():
    ap = argparse.ArgumentParser(description="Make a 32x32 GIF for the Pixoo-Max panel.")
    ap.add_argument("src"); ap.add_argument("dst", nargs="?")
    ap.add_argument("--info", action="store_true"); ap.add_argument("--preview")
    ap.add_argument("--crop", help="x,y,size of the square to use (default: centre)")
    ap.add_argument("--nearest", action="store_true", help="nearest pixel instead of averaging")
    ap.add_argument("--max-frames", type=int, default=0)
    ap.add_argument("--colors", type=int, default=255)
    a = ap.parse_args()

    w, h, frames = read_gif(a.src)
    total = sum(dl for _, dl in frames)
    print(f"{a.src}: {w}x{h}, {len(frames)} frames, {total / 1000:.1f} s")
    if a.preview:
        f0 = frames[0][0][:]
        for y in range(h):                     # faint 32-px grid helps choosing --crop
            for x in range(w):
                if (x % 32 == 0 or y % 32 == 0) and f0[y * w + x]:
                    c = f0[y * w + x]; f0[y * w + x] = (min(255, c[0] + 60), c[1], c[2])
        png(a.preview, w, h, f0, max(1, 640 // max(w, h)))
        print("preview:", a.preview)
    if a.info or not a.dst:
        return

    if a.crop:
        cx, cy, cs = (int(v) for v in a.crop.split(","))
    else:
        cs = min(w, h); cx, cy = (w - cs) // 2, (h - cs) // 2
    if cx < 0 or cy < 0 or cx + cs > w or cy + cs > h or cs < N:
        raise SystemExit(f"crop {cx},{cy},{cs} is outside the {w}x{h} image (size must be >= {N})")

    if a.max_frames and len(frames) > a.max_frames:  # thin out, keep total duration
        step = len(frames) / a.max_frames
        kept = []
        for k in range(a.max_frames):
            lo, hi = int(k * step), int((k + 1) * step)
            kept.append((frames[lo][0], sum(dl for _, dl in frames[lo:hi])))
        frames = kept

    small = [(scale(px, w, (cx, cy, cs), a.nearest), dl) for px, dl in frames]
    hist = {}
    for px, _ in small:
        for c in px:
            hist[c] = hist.get(c, 0) + 1
    pal = sorted(hist) if len(hist) <= a.colors else median_cut(hist, a.colors)
    lookup = {}
    def near(c):
        if c not in lookup:
            lookup[c] = min(range(len(pal)), key=lambda i: sum((c[j] - pal[i][j]) ** 2 for j in range(3)))
        return lookup[c]
    out = [([near(c) for c in px], dl) for px, dl in small]
    size = write_gif(a.dst, out, pal)
    print(f"{a.dst}: 32x32, {len(out)} frames, {len(pal)} colours, {size / 1024:.1f} KB (crop {cx},{cy},{cs})")


if __name__ == "__main__":
    main()
