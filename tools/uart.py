import csv, sys
path, freq, baud, name = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]), sys.argv[4]
rows = list(csv.reader(open(path))); c = rows[0].index(name)
col = [int(r[c]) for r in rows[1:]]
spb = freq / baud; i = 1001; frames = []; cur = []; last = None
while i < len(col) - int(spb * 10):
    if col[i-1] == 1 and col[i] == 0:  # start bit
        bits = [col[int(i + spb * (k + 1.5))] for k in range(8)]
        stop = col[int(i + spb * 9.5)]
        byte = sum(b << k for k, b in enumerate(bits))
        if last is not None and i - last > spb * 30: frames.append(cur); cur = []
        cur.append((byte, stop)); last = i
        i += int(spb * 9.6)
    else: i += 1
frames.append(cur)
for f in frames:
    print(" ".join(f"{b:02X}" + ("" if s else "!") for b, s in f), "|", "".join(chr(b) if 32 <= b < 127 else "." for b, _ in f))
