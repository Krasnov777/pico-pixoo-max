# Pixoo-Max LED board driver: sends 32x32 RGB frames over SPI, the same way the stock Anyka mainboard did.
# Protocol: see PROTOCOL.md. Wiring: see enable_test.py header.
import rp2, time
from machine import Pin

W = H = 32
FRAME = W * H * 3          # 3072
CHUNK = 502
SPI_HZ = 4_000_000

# --- static lines (stock state) ---
Pin(2, Pin.IN)                         # P3: jumpered to 3V3 on the board, never drive low
Pin(3, Pin.OUT, value=1)               # P14: high (power enable, with P15)
Pin(4, Pin.OUT, value=1)               # P15: high
cs = Pin(7, Pin.OUT, value=1)          # P11: SPI CS, active low

# --- SPI mode 0, MSB first, via PIO: SCK = side-set GP8, MOSI = out GP9 ---
@rp2.asm_pio(out_shiftdir=rp2.PIO.SHIFT_LEFT, autopull=True, pull_thresh=8,
             sideset_init=rp2.PIO.OUT_LOW, out_init=rp2.PIO.OUT_LOW)
def spi_tx():
    out(pins, 1).side(0)   [1]
    nop().side(1)          [1]

sm = rp2.StateMachine(0, spi_tx, freq=SPI_HZ * 4, sideset_base=Pin(8), out_base=Pin(9))
sm.active(1)

def xfer(buf):
    cs.value(0)
    sm.put(buf, 24)                    # each byte shifted into the top of the 32-bit word
    while sm.tx_fifo():
        pass
    time.sleep_us(8 * 1_000_000 // SPI_HZ + 2)   # let the last byte shift out
    cs.value(1)

def msg(cmd, data):
    n = len(data)
    return bytes((0xAA, n & 0xFF, n >> 8, cmd)) + data + b"\xBB"

def send_frame(fb, seq, brightness):
    seq &= 0xFF
    for off in range(0, FRAME, CHUNK):
        n = min(CHUNK, FRAME - off)
        m = msg(0x20, bytes((seq, FRAME & 0xFF, FRAME >> 8, off & 0xFF, off >> 8)) + fb[off:off + n])
        if off + n >= FRAME:   # last transfer: frame tail + brightness + 0x10 + 0x21 (128 bytes total)
            m += msg(0x01, bytes((brightness,))) + msg(0x10, b"\x00") + msg(0x21, bytes(41))
        xfer(m)
        time.sleep_us(100)

def test_pattern():
    fb = bytearray(FRAME)
    def px(x, y, r, g, b):
        i = (y * W + x) * 3; fb[i] = r; fb[i + 1] = g; fb[i + 2] = b
    for i in range(W):                 # dim white border
        for x, y in ((i, 0), (i, H - 1), (0, i), (W - 1, i)):
            px(x, y, 24, 24, 24)
    for dx in range(3):                # corner markers
        for dy in range(3):
            px(1 + dx, 1 + dy, 128, 0, 0)          # top-left: red
            px(W - 4 + dx, 1 + dy, 0, 128, 0)      # top-right: green
            px(1 + dx, H - 4 + dy, 0, 0, 128)      # bottom-left: blue
            px(W - 4 + dx, H - 4 + dy, 96, 96, 96) # bottom-right: white
    return fb

def run(seconds=60, brightness=0):
    fb = test_pattern()
    seq, t0 = 0, time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < seconds * 1000:
        t = time.ticks_ms()
        send_frame(fb, seq, brightness)
        seq += 1
        time.sleep_ms(max(0, 20 - time.ticks_diff(time.ticks_ms(), t)))
    print("sent", seq, "frames")

if __name__ == "__main__":   # `mpremote run sender.py`; importable from diag.py
    run()
