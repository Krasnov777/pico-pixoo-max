# Drive the static lines like the stock mainboard did, then watch RX0 for GD32 UART activity.
# Pico GPIO -> LED-board pad (FFC pin):
#   GP2 -> P3 (1)   [jumpered to 3V3 on the board: keep as INPUT, never drive low]
#   GP3 -> P14 (4)  GP4 -> P15 (5)  GP5 -> P16 (6)  GP6 -> RX0 (7, GD32 UART TX)
#   GP7 -> P11 (8, SPI CS)  GP8 -> P10 (9, SCK)  GP9 -> P9 (10, MOSI)
#   GP10 -> P17 (11)  GP11 -> P13 (13)
from machine import Pin
import time

Pin(2, Pin.IN)                       # P3: already high via jumper
p14 = Pin(3, Pin.OUT, value=1)
p15 = Pin(4, Pin.OUT, value=1)
cs = Pin(7, Pin.OUT, value=1)        # SPI idle: CS high
sck = Pin(8, Pin.OUT, value=0)
mosi = Pin(9, Pin.OUT, value=0)
rx0 = Pin(6, Pin.IN)

def watch(ms=1000):
    edges, last, highs, n = 0, rx0.value(), 0, 0
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < ms:
        v = rx0.value(); n += 1; highs += v
        if v != last: edges += 1; last = v
    return edges, highs * 100 // n

for i in range(5):
    e, h = watch()
    print("t=%ds RX0 edges=%d high=%d%%" % (i + 1, e, h))
