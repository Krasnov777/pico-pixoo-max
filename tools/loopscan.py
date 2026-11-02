import csv, sys, glob
F = 100000.0
for path in sorted(glob.glob(sys.argv[1] + "/*.csv")):
    rows = list(csv.reader(open(path)))
    if len(rows) < 100: print(path, "empty"); continue
    h = rows[0]; data = [[int(x) for x in r] for r in rows[1:]][101:]
    notes = []
    for c, name in enumerate(h):
        col = [r[c] for r in data]
        e = sum(1 for i in range(1, len(col)) if col[i] != col[i-1])
        if name not in ("FFC8_P11", "FFC9_P10", "FFC10_P9", "FFC7_RX0") and e: notes.append(f"{name}:{e} edges")
    cs = [r[h.index("FFC8_P11")] for r in data]
    falls = [i for i in range(1, len(cs)) if cs[i-1] == 1 and cs[i] == 0]
    # cluster CS windows into frames (gap > 2 ms)
    clusters = []
    for f in falls:
        if clusters and f - clusters[-1][-1] < 200: clusters[-1].append(f)
        else: clusters.append([f])
    sizes = [len(c) for c in clusters]
    odd = [(round(c[0]/F*1e3, 1), len(c)) for c in clusters if len(c) != 7]
    starts = [c[0] for c in clusters]; gaps = sorted(set(round((b-a)/F*1e3) for a, b in zip(starts, starts[1:])))
    print(f"{path.split('/')[-1]} frames={len(clusters)} sizes={sorted(set(sizes))} frame_gaps_ms={gaps} odd={odd[:6]} {' '.join(notes)}")
