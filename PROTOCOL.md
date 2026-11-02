# Pixoo-Max internal protocol (mainboard ↔ LED board)

Reverse-engineered from logic-analyzer captures of a stock Divoom Pixoo-Max: Pico W running [gusmanb LogicAnalyzer](https://github.com/gusmanb/logicanalyzer), 100 MS/s. Sample captures are in [`captures/`](captures/) and the decoders in [`tools/`](tools/). How it was found: [docs/REVERSE-ENGINEERING.md](docs/REVERSE-ENGINEERING.md).

Boards: **MainBoard REV1-2-1** (Anyka AK1052 Bluetooth SoC) → 14-pin FFC → **LEDBoard REV1-2** (GigaDevice GD32F330G8, which does all scanning and PWM).

## Physical layer

| FFC pin | LED-board pad | Function | Direction |
|---|---|---|---|
| 2, 3, 12 | P4, MARK3, — | GND | |
| 14 | P18 | supply, ~3.6 V stock (Li-ion rail). 3.3 V works | → LED board |
| 4, 5 | P14, P15 | **power enable**, high = LED board on | → LED board |
| 1 | P3 | high while running (1 kΩ pull-down on the LED board) | → LED board |
| 6, 11, 13 | P16, P17, P13 | low while running. Purpose unknown | → LED board |
| **8** | **P11** | **SPI CS**, active low | → LED board |
| **9** | **P10** | **SPI SCK**: stock ~33 MHz, idle low; 4 MHz works | → LED board |
| **10** | **P9** | **SPI MOSI** | → LED board |
| **7** | **RX0** | **UART 115200 8N1**: status after each frame | ← LED board |

Logic levels are 3.3 V. SPI is **mode 0** (data sampled on the rising edge), **MSB first**.

## Message format

All traffic, in both directions, uses one framing:

```
AA | len (u16, little-endian) | cmd (u8) | data[len] | BB
```

`len` counts the data bytes after `cmd`. Several messages can follow each other inside one CS-low transfer.

## A frame (SPI, every 20 ms = 50 Hz)

One 32×32 frame = **7 CS-low transfers**, ~126 µs each, ~100–230 µs apart:

| Transfer | Clocked bytes | Contents |
|---|---|---|
| 1 … 6 | 512 | one `0x20` message, 502 pixel bytes |
| 7 | 128 | the last `0x20` message (60 pixel bytes), then `0x01` (brightness), `0x10`, `0x21` |

Transfer 7, byte for byte, after the frame chunk (at maximum brightness):

```
AA 01 00 01 1E BB                  brightness = 0x1E
AA 01 00 10 00 BB                  unknown, always 0
AA 29 00 21 [41 × 00] BB           unknown, always zeros
```

Transfers 1–6 are exactly 512 bytes (`1 + 2 + 1 + 5 + 502 + 1`). Transfer 7 is exactly 128 bytes (`70 + 6 + 6 + 46`), so there's no padding.

## Commands

| cmd | len | data | meaning |
|---|---|---|---|
| **0x20** | 5 + N | `seq` u8 · `total` u16 = 3072 (`00 0C`) · `offset` u16 · N bytes RGB | **frame chunk**. `seq` is the same in all chunks of a frame and changes per frame. Offsets 0, 502, 1004, 1506, 2008, 2510, 3012; N = 502 (last 60) |
| **0x01** | 1 | `0x00` … `0x1E` | **brightness**. The app's minimum sends 0x00, its maximum 0x1E (30). Driven by the Pico, 0 looks almost dark |
| 0x10 | 1 | `0x00` | unknown. Always 0 in every capture |
| 0x21 | 41 | zeros | unknown. Always zeros |

### Frame buffer

**32 × 32 × 3 = 3072 bytes, RGB888**, row-major: byte 0 is the top-left pixel's red, rows left → right, top → bottom.

Verified by:
- a solid red screen = `FF 00 00` everywhere (both brightness extremes);
- corner markers sent from the Pico.

Brightness is **not** applied to the pixel values; it's only the `0x01` message.

## Status (UART, LED board → mainboard)

115200 8N1, sent after each frame the GD32 receives. Silent when no frames arrive:

```
AA 04 00 10 7E 78 68 78 BB          cmd 0x10, 4 data bytes
```

The meaning of the 4 bytes is unknown (buttons, microphone or light sensor are candidates). This firmware only uses the line as a "frame accepted" check.

## Driving the LED board without the mainboard

Verified with a Pico W (this repository):
1. Supply **3.3 V on P18** (FFC 14) and GND.
2. Drive **P14 and P15 high**. Until then the LED board's own 3.3 V rail stays at 0 V. Drive P3 high and P16/P17/P13 low, as stock.
3. Send the 7 transfers every 20 ms, with an incrementing `seq` and the `0x01 / 0x10 / 0x21` messages in transfer 7. SPI at 4 MHz is plenty: 3584 bytes take ~7 ms.
4. The status message on RX0 after each frame confirms the board accepted it.

The stock mainboard must be disconnected; two SPI masters can't share the bus.

## Open questions

- Meaning of `0x10` and `0x21` (maybe text/effect settings the app never used here) and of the 4 status bytes.
- Whether the GD32 needs the 50 Hz stream, or keeps the last frame when frames stop (it keeps showing the last frame for at least a while).
- Other commands the stock firmware may send at boot or for other app features. Only steady-state traffic was captured.
