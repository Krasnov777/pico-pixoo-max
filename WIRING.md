# Wiring

The Pico W is wired to **test pads on the back of the Pixoo-Max LED board** (the big square board, the side with the "Pixoo MAX LEDBoard REV1-2" silkscreen). The original mainboard (the small L-shaped board with USB-C and the Bluetooth chip) is **unplugged** and kept aside. The battery is removed.

<p align="center"><img src="docs/images/both-boards.jpg" width="560" alt="LED board (back) and mainboard joined by the 14-pin FFC"><br>
<sub>LED board (back) and the original mainboard, joined by the 14-pin FFC. This project replaces the small board.</sub></p>

## Pin map

| Pico W GPIO | Pico pin | LED-board pad | FFC pin | Function |
|---|---|---|---|---|
| GP2 | 4 | **P3** | 1 | held high (the board has a 1 kΩ pull-down) |
| GP3 | 5 | **P14** | 4 | **power enable**: the LED board's 3.3 V rail stays off until P14/P15 are high |
| GP4 | 6 | **P15** | 5 | **power enable** |
| GP5 | 7 | **P16** | 6 | held low (stock level, 11 kΩ pull-down) |
| GP6 | 9 | **RX0** | 7 | GD32 UART TX, 115200 8N1. Optional: link check only |
| GP7 | 10 | **P11** | 8 | SPI **CS** (active low) |
| GP8 | 11 | **P10** | 9 | SPI **SCK** (must be MOSI − 1: PIO side-set) |
| GP9 | 12 | **P9** | 10 | SPI **MOSI** |
| GP10 | 14 | **P17** | 11 | held low (stock level) |
| GP11 | 15 | **P13** | 13 | held low (stock level) |
| GND | 3 | **P4** | 2 | ground (FFC 3 and 12 are ground too) |
| **3V3 OUT** | **36** | **P18** | 14 | **LED-board supply. Never 5 V** |

Any GPIO can be moved in `firmware/src/board_config.h`, except that SCK must stay one below MOSI.

**Not used:** the panel's buttons, microphone and buzzer. They are on a separate harness to the old mainboard.

<p align="center"><img src="docs/images/ledboard-mcu-pads.jpg" width="420" alt="LED board close-up: GD32F330 MCU with SWD pads, ICN74HC245 buffers, ICN2012 row driver, 3.3 V LDO"><br>
<sub>The LED board's own MCU (GD32F330G8, with SWD pads), its buffers, a row driver and the 3.3 V LDO.</sub></p>

The P-numbered pads were mapped by continuity (beep mode) from each FFC contact. These are the original notes:

<p align="center"><img src="docs/images/notes-pin-to-pad-map.jpg" width="320" alt="Handwritten FFC pin to pad map"> <img src="docs/images/notes-ffc-voltages.jpg" width="320" alt="Handwritten FFC voltage measurements"></p>

FFC pin numbers count left → right, looking at the back of the LED board with the silkscreen readable. That may not match the connector's own pin-1 mark.

## Power

- **The Pico is the only power input.** 5 V USB into the Pico (micro-USB, or VSYS pin 39). The LED board gets **3.3 V from the Pico's 3V3 OUT** on P18.
- The stock mainboard fed **~3.6 V** there (the Li-ion rail). 3.3 V works: the board's own LDO and the GD32 are happy, and the LEDs are fine.
- Measured at the 5 V USB input: **~1 W** with the normal (mostly dark) screens, **~1.5 W** at full white and maximum brightness (`POST /api/test?p=white&b=30`). That's ≈ 300 mA from the Pico's 3V3 rail in the worst case, within what it supplies. If you want headroom, feed P18 from an adjustable buck converter set to **3.6 V** instead (common GND; leave the Pico's 3V3 unconnected to P18).
- **Never put 5 V on P18.** The LED board was designed for a single Li-ion cell (3.0–4.2 V).

## Soldering tips

- The pads are small but much easier than the 0.5 mm FFC legs. Pre-tin the wire, flux, a quick touch.
- Thin wire works best: strands from an old IDE/floppy ribbon cable, or 30 AWG.
- Tape the wires down and add strain relief (tape or hot glue), so a tug can't lift a pad.
- **Before powering on, beep neighbouring wires against each other**, especially P18 (3.3 V) against GND.
- With the ribbon cable still connected to the old mainboard you get two SPI masters. Unplug it from the LED board before the Pico drives the bus.

## Optional: debug access

- The **SWD pads** next to the GD32 (`SWC`, `SWD`, `3V3`, `RST`, `GND3`) give debug access to the LED board's MCU. Not needed for this project, and the stock GD32 firmware is left untouched.
- The **status UART** (RX0 → GP6) carries `AA 04 00 10 xx xx xx xx BB` after every frame the GD32 accepts. The firmware only counts edges on it to report "panel link OK".
