import csv, sys
path, freq, gap = sys.argv[1], float(sys.argv[2]), int(sys.argv[3])
chans = sys.argv[4].split(",")
rows = list(csv.reader(open(path))); hdr = rows[0]
data = [[int(x) for x in r] for r in rows[1:]]
for name in chans:
    c = hdr.index(name); col = [r[c] for r in data]
    edges = [i for i in range(1001, len(col)) if col[i] != col[i-1]]
    # group edges into bursts separated by > gap samples
    bursts = []
    for e in edges:
        if bursts and e - bursts[-1][1] <= gap: bursts[-1][1] = e; bursts[-1][2] += 1
        else: bursts.append([e, e, 1])
    print(f"--- {name}: {len(bursts)} bursts")
    for s, e, k in bursts[:40]:
        print(f"  {s/freq*1e3:8.3f}ms .. {e/freq*1e3:8.3f}ms  len={(e-s)/freq*1e6:8.1f}us edges={k}")
