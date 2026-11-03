#!/usr/bin/env python3
"""Stream live 32x32 frames to the panel (firmware 0.7+, see firmware/src/stream.h).

    export PIXOO_PASSWORD=...                       # the web page password (user admin)
    python3 tools/stream.py <device-ip> --test                 # a moving test pattern
    python3 tools/stream.py <device-ip> --gif any.gif          # play a GIF from the computer
    python3 tools/stream.py <device-ip> --ffmpeg -i video.mp4  # anything ffmpeg can read
    python3 tools/stream.py <device-ip> --ffmpeg -f avfoundation -framerate 30 -i 1 \\
        --crop 640:640:100:200                                 # a region of the Mac's screen

The panel shows the stream while frames arrive and goes back to its screens
1.5 s after the last one. Only --ffmpeg needs anything installed (ffmpeg);
screen capture on macOS also needs the Screen Recording permission for the
terminal. Frames: three UDP packets each, "PXS1" | token | seq | chunk | count | RGB.
"""
import argparse, base64, json, math, os, socket, struct, subprocess, sys, time, urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
N, FRAME, CHUNK = 32, 32 * 32 * 3, 1024


def session(ip, user, pw):
    auth = {"Authorization": "Basic " + base64.b64encode(f"{user}:{pw}".encode()).decode()}
    r = urllib.request.urlopen(urllib.request.Request(f"http://{ip}/api/stream", b"", auth, method="POST"), timeout=5)
    d = json.loads(r.read())
    return d["port"], bytes.fromhex(d["token"])


class Sender:
    def __init__(self, ip, port, token):
        self.addr, self.token, self.seq = (ip, port), token, 0
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    def send(self, rgb):
        assert len(rgb) == FRAME
        n = (FRAME + CHUNK - 1) // CHUNK
        for k in range(n):
            hdr = b"PXS1" + self.token + struct.pack("<HBB", self.seq & 0xFFFF, k, n)
            self.sock.sendto(hdr + rgb[k * CHUNK:(k + 1) * CHUNK], self.addr)
        self.seq += 1


def test_frames():
    t = 0
    while True:
        px = bytearray()
        for y in range(N):
            for x in range(N):
                v = math.sin(x / 5 + t) + math.sin(y / 4 - t * 1.3) + math.sin((x + y) / 7 + t * 0.7)
                px += bytes(int(127 + 127 * math.sin(v * math.pi / 2 + o)) for o in (0, 2.1, 4.2))
        yield bytes(px)
        t += 0.08


def gif_frames(path):
    import gif32
    w, h, frames = gif32.read_gif(path)
    s = min(w, h)
    crop = ((w - s) // 2, (h - s) // 2, s)
    scaled = [(b"".join(bytes(c) for c in (gif32.scale(px, w, crop, s <= N) if (w, h) != (N, N) else [c or (0, 0, 0) for c in px])), d)
              for px, d in frames]
    while True:
        for rgb, delay in scaled:
            yield rgb, delay / 1000


def ffmpeg_frames(args, fps, crop):
    vf = (f"crop={crop}," if crop else "") + f"scale={N}:{N}:flags=area"
    cmd = ["ffmpeg", "-loglevel", "error"] + args + ["-vf", vf, "-r", str(fps), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE)
    while True:
        b = p.stdout.read(FRAME)
        if len(b) < FRAME:
            return
        yield b


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ip")
    ap.add_argument("--user", default="admin")
    ap.add_argument("--password", default=os.environ.get("PIXOO_PASSWORD"))
    ap.add_argument("--fps", type=float, default=25)
    ap.add_argument("--seconds", type=float, default=0, help="stop after this long (0 = until Ctrl+C)")
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--test", action="store_true")
    src.add_argument("--gif")
    src.add_argument("--ffmpeg", nargs=argparse.REMAINDER, help="ffmpeg input arguments (put this option last)")
    ap.add_argument("--crop", help="ffmpeg crop w:h:x:y before scaling (put it before --ffmpeg)")
    a = ap.parse_args()
    if not a.password:
        sys.exit("set PIXOO_PASSWORD or pass --password")
    port, token = session(a.ip, a.user, a.password)
    tx = Sender(a.ip, port, token)
    print(f"streaming to {a.ip}:{port}, Ctrl+C to stop")
    t_end = time.time() + a.seconds if a.seconds else None
    if a.gif:
        source = gif_frames(a.gif)
    elif a.ffmpeg is not None:
        source = ((f, 1 / a.fps) for f in ffmpeg_frames(a.ffmpeg, a.fps, a.crop))
    else:
        source = ((f, 1 / a.fps) for f in test_frames())
    nxt = time.time()
    try:
        for rgb, dt in source:
            tx.send(rgb)
            nxt += dt
            time.sleep(max(0, nxt - time.time()))
            if t_end and time.time() > t_end:
                break
    except KeyboardInterrupt:
        pass
    print(f"sent {tx.seq} frames")


if __name__ == "__main__":
    main()
