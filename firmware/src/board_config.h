// Pin map: the only place hardware pins are written down.
//
// Pico W GPIO → Pixoo-Max LED-board test pad [FFC pin]. The LED board runs a
// GD32F330 that takes 32x32 RGB frames over SPI and does all LED scanning;
// see PROTOCOL.md for the packet format.
#pragma once
#include <stdint.h>

constexpr uint8_t PIN_P3     = 2;   // P3  [1]  high while running (1 kΩ pull-down on the board)
constexpr uint8_t PIN_EN_A   = 3;   // P14 [4]  power enable: LED board 3V3 is off until high
constexpr uint8_t PIN_EN_B   = 4;   // P15 [5]  power enable
constexpr uint8_t PIN_P16    = 5;   // P16 [6]  low (stock level)
constexpr uint8_t PIN_STATUS = 6;   // RX0 [7]  GD32 UART TX, 115200: one status message per frame received
constexpr uint8_t PIN_CS     = 7;   // P11 [8]  SPI CS, active low
constexpr uint8_t PIN_SCK    = 8;   // P10 [9]  SPI SCK  (PIO side-set; must be MOSI - 1)
constexpr uint8_t PIN_MOSI   = 9;   // P9  [10] SPI MOSI (PIO out)
constexpr uint8_t PIN_P17    = 10;  // P17 [11] low (stock level)
constexpr uint8_t PIN_P13    = 11;  // P13 [13] low (stock level)
// FFC [14] (P18) = LED-board supply, from the Pico 3V3 pin. Never 5 V.

constexpr int      PANEL_W      = 32;
constexpr int      PANEL_H      = 32;
constexpr uint32_t PANEL_SPI_HZ = 4000000;   // stock runs ~33 MHz; 4 MHz is verified and plenty
constexpr uint8_t  PANEL_BRIGHT_MAX = 30;    // stock app range: 0x00 (min) .. 0x1E (max)
