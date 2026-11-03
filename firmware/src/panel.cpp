#include "panel.h"
#include "board_config.h"

#include <Arduino.h>
#include <string.h>
#include <initializer_list>
#include <hardware/pio.h>
#include <hardware/clocks.h>
#include <pico/mutex.h>

namespace panel {
namespace {

constexpr size_t   FRAME     = PANEL_W * PANEL_H * 3;   // 3072
constexpr size_t   CHUNK     = 502;                     // pixel bytes per 512-byte transfer
constexpr uint32_t PERIOD_US = 20000;                   // 50 Hz, as stock

// SPI mode 0, MSB first, 4 PIO cycles per bit:
//   out pins, 1   side 0 [1]
//   nop           side 1 [1]
const uint16_t SPI_INSNS[] = {0x6101, 0xB142};
const pio_program_t SPI_PROG = {SPI_INSNS, 2, -1};

auto_init_mutex(fb_lock);
uint8_t front[FRAME];          // core 0 writes (under fb_lock)
uint8_t tx[FRAME];             // core 1's copy for the current frame
uint8_t pkt[512];

PIO  pio;
uint sm;
bool ready = false;

volatile uint8_t  bright     = 20;
volatile bool     want_power = true;
volatile bool     is_power   = false;
volatile uint32_t sent       = 0;
volatile uint32_t edges      = 0;
volatile uint32_t last_ack_ms = 0;
uint32_t seen_edges = 0;
uint8_t  seq = 0;

void on_status_edge() { edges++; }

void power_pins(bool on) {
    digitalWrite(PIN_P3, on);
    digitalWrite(PIN_EN_A, on);
    digitalWrite(PIN_EN_B, on);
    is_power = on;
}

void xfer(const uint8_t* b, size_t n) {
    gpio_put(PIN_CS, 0);
    for (size_t i = 0; i < n; i++) pio_sm_put_blocking(pio, sm, (uint32_t)b[i] << 24);
    // Done when the FIFO is empty and the last byte has shifted out. Bounded:
    // never spin forever on a missed flag (core 1 would freeze the panel).
    uint32_t t0 = time_us_32();
    while (!pio_sm_is_tx_fifo_empty(pio, sm) && time_us_32() - t0 < 2000) tight_loop_contents();
    busy_wait_us_32(8 * 1000000 / PANEL_SPI_HZ + 2);           // last byte on the wire
    gpio_put(PIN_CS, 1);
}

size_t put_msg(uint8_t* p, uint8_t cmd, const uint8_t* data, size_t n) {
    p[0] = 0xAA; p[1] = n & 0xFF; p[2] = n >> 8; p[3] = cmd;
    memcpy(p + 4, data, n);
    p[4 + n] = 0xBB;
    return n + 5;
}

void send_frame() {
    mutex_enter_blocking(&fb_lock);
    memcpy(tx, front, FRAME);
    mutex_exit(&fb_lock);

    for (size_t off = 0; off < FRAME; off += CHUNK) {
        size_t n = FRAME - off < CHUNK ? FRAME - off : CHUNK;
        // 0x20 frame chunk: seq, total (u16), offset (u16), RGB bytes
        size_t len = 5 + n;
        uint8_t* p = pkt;
        p[0] = 0xAA; p[1] = len & 0xFF; p[2] = len >> 8; p[3] = 0x20;
        p[4] = seq; p[5] = FRAME & 0xFF; p[6] = FRAME >> 8; p[7] = off & 0xFF; p[8] = off >> 8;
        memcpy(p + 9, tx + off, n);
        p[9 + n] = 0xBB;
        size_t k = 10 + n;
        if (off + n >= FRAME) {
            // Last transfer also carries brightness and the two (always-zero) stock messages.
            static const uint8_t zeros[41] = {};
            uint8_t b = bright;
            k += put_msg(pkt + k, 0x01, &b, 1);
            k += put_msg(pkt + k, 0x10, zeros, 1);
            k += put_msg(pkt + k, 0x21, zeros, 41);
        }
        xfer(pkt, k);
        delayMicroseconds(100);
    }
    seq++;
    sent++;
}

bool claim_pio() {
    PIO blocks[] = {pio0, pio1};
    for (PIO b : blocks) {
        if (!pio_can_add_program(b, &SPI_PROG)) continue;
        int s = pio_claim_unused_sm(b, false);
        if (s < 0) continue;
        pio = b;
        sm  = (uint)s;
        return true;
    }
    return false;
}

}  // namespace

void begin() {
    pinMode(PIN_P3, OUTPUT);
    pinMode(PIN_EN_A, OUTPUT);
    pinMode(PIN_EN_B, OUTPUT);
    for (uint8_t p : {PIN_P16, PIN_P17, PIN_P13}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
    gpio_init(PIN_CS);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_put(PIN_CS, 1);
    pinMode(PIN_STATUS, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_STATUS), on_status_edge, FALLING);

    if (!claim_pio()) { Serial.println("[panel] no free PIO state machine"); return; }
    uint offset = pio_add_program(pio, &SPI_PROG);
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, offset, offset + 1);
    sm_config_set_sideset(&c, 1, false, false);
    sm_config_set_sideset_pins(&c, PIN_SCK);
    sm_config_set_out_pins(&c, PIN_MOSI, 1);
    sm_config_set_out_shift(&c, false, true, 8);     // shift left (MSB first), autopull every 8 bits
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / (4.0f * PANEL_SPI_HZ));
    pio_gpio_init(pio, PIN_SCK);
    pio_gpio_init(pio, PIN_MOSI);
    pio_sm_set_consecutive_pindirs(pio, sm, PIN_SCK, 2, true);
    pio_sm_init(pio, sm, offset, &c);
    pio_sm_set_enabled(pio, sm, true);
    ready = true;
    power_pins(want_power);
}

void loop() {
    static uint32_t next = 0;
    if (!ready) return;
    if (want_power != is_power) power_pins(want_power);

    uint32_t now = micros();
    if ((int32_t)(now - next) < 0) return;
    next = ((int32_t)(now - next) > (int32_t)PERIOD_US) ? now + PERIOD_US : next + PERIOD_US;

    if (edges != seen_edges) { seen_edges = edges; last_ack_ms = millis(); }
    if (is_power) send_frame();
}

void present(const uint8_t* rgb) {
    mutex_enter_blocking(&fb_lock);
    memcpy(front, rgb, FRAME);
    mutex_exit(&fb_lock);
}

void set_brightness(uint8_t level) { bright = level > PANEL_BRIGHT_MAX ? PANEL_BRIGHT_MAX : level; }
void set_power(bool on) { want_power = on; }
bool powered() { return is_power; }
uint32_t frames_sent() { return sent; }
bool link_ok() { return is_power && millis() - last_ack_ms < 1000; }

}  // namespace panel
