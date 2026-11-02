import csv, sys
from collections import Counter
path, freq = sys.argv[1], float(sys.argv[2])
rows = list(csv.reader(open(path)))
hdr, data = rows[0], [[int(x) for x in r] for r in rows[1:]]
n = len(data); print(f"{n} samples, {n/freq*1e3:.2f} ms @ {freq/1e6} MHz")
for c, name in enumerate(hdr):
    col = [r[c] for r in data]
    edges = [i for i in range(1, n) if col[i] != col[i-1]]
    high = sum(col)/n
    # pulse widths (in samples)
    widths = [edges[i+1]-edges[i] for i in range(len(edges)-1)]
    lo = Counter(); hi = Counter()
    for i in range(len(edges)-1):
        (hi if col[edges[i]] else lo)[edges[i+1]-edges[i]] += 1
    print(f"{name:10s} high={high*100:5.1f}%  edges={len(edges):6d}  "
          f"first={edges[0] if edges else '-'}  "
          f"minw={min(widths) if widths else '-'}  "
          f"hi_w={hi.most_common(4)}  lo_w={lo.most_common(4)}")
