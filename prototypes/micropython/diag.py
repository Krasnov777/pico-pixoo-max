# Diagnostic: read GD32 UART status (RX0 on GP6) via PIO, before and while sending frames.
import rp2, time
from machine import Pin

@rp2.asm_pio(in_shiftdir=rp2.PIO.SHIFT_RIGHT)
def uart_rx():
    label("start")
    wait(0, pin, 0)
    set(x, 7)                 [10]
    label("bitloop")
    in_(pins, 1)
    jmp(x_dec, "bitloop")     [6]
    jmp(pin, "good")
    wait(1, pin, 0)
    jmp("start")
    label("good")
    push(block)

rx = rp2.StateMachine(4, uart_rx, freq=8 * 115200, in_base=Pin(6, Pin.IN, Pin.PULL_UP), jmp_pin=Pin(6))
rx.active(1)

def read_status(ms):
    out = bytearray(); t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < ms:
        while rx.rx_fifo():
            out.append(rx.get() >> 24)
    return out

for p in (5, 10, 11):          # P16, P17, P13 low like stock
    Pin(p, Pin.OUT, value=0)


import sender as S   # copy it first: mpremote cp sender.py :sender.py
print("status before sending:", read_status(300).hex(" "))
fb = S.test_pattern()
for bright in (0, 15, 30):
    t0 = time.ticks_ms(); seq = 0; buf = bytearray()
    while time.ticks_diff(time.ticks_ms(), t0) < 4000:
        t = time.ticks_ms(); S.send_frame(fb, seq, bright); seq += 1
        while rx.rx_fifo(): buf.append(rx.get() >> 24)
        time.sleep_ms(max(0, 20 - time.ticks_diff(time.ticks_ms(), t)))
    print("brightness", bright, "frames", seq, "status:", buf[-40:].hex(" "))
