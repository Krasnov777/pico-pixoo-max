# Grab what the panel shows right now (GET /api/frame) as a 10x PNG.
# Usage: python3 grab.py <device-ip> <web-password> <screen 0-3 | -> <out.png>
import sys, zlib, struct, urllib.request, base64
ip, pw, n, out = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
auth = {"Authorization": "Basic " + base64.b64encode(f"admin:{pw}".encode()).decode()}
if n != "-":
    urllib.request.urlopen(urllib.request.Request(f"http://{ip}/api/screen?n={n}", b"", auth, method="POST"), timeout=5)
    import time; time.sleep(1.5)
h = urllib.request.urlopen(urllib.request.Request(f"http://{ip}/api/frame", headers=auth), timeout=5).read().decode().strip()
fb = bytes.fromhex(h); S = 10
raw = b"".join(b"\0" + b"".join(fb[((y//S)*32+x//S)*3:((y//S)*32+x//S)*3+3] for x in range(32*S)) for y in range(32*S))
c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", 32*S, 32*S, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw)) + c(b"IEND", b""))
