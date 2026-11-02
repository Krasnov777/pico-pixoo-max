import csv, sys
path = sys.argv[1]; edge = sys.argv[2] if len(sys.argv) > 2 else "rise"; off = int(sys.argv[3]) if len(sys.argv) > 3 else 0
rows = list(csv.reader(open(path))); h = rows[0]
cs_i, ck_i, d_i = h.index("FFC8_P11"), h.index("FFC9_P10"), h.index("FFC10_P9")
cs = [int(r[cs_i]) for r in rows[1:]]; ck = [int(r[ck_i]) for r in rows[1:]]; d = [int(r[d_i]) for r in rows[1:]]
n = len(cs); i = 1; windows = []
while i < n:
    if cs[i-1] == 1 and cs[i] == 0:
        j = i
        while j < n and cs[j] == 0: j += 1
        bits = []
        for k in range(i + 1, j):
            if (edge == "rise" and ck[k-1] == 0 and ck[k] == 1) or (edge == "fall" and ck[k-1] == 1 and ck[k] == 0):
                bits.append(d[min(k + off, n - 1)])
        windows.append((i, j, bits, j < n)); i = j
    i += 1
for s, e, bits, complete in windows:
    by = bytes(sum(b << (7 - t) for t, b in enumerate(bits[x:x+8])) for x in range(0, len(bits) - len(bits) % 8, 8))
    print(f"window {s/1e5:.3f}ms len={(e-s)/100:.1f}us clocks={len(bits)} {'complete' if complete else 'TRUNCATED'} bytes={len(by)}")
    print("  head:", by[:48].hex(" "))
    print("  tail:", by[-16:].hex(" "))
