# Capture tools

Decoders used to reverse-engineer the link, with Python 3 and no dependencies. Captures are CSV exports of [gusmanb LogicAnalyzer](https://github.com/gusmanb/logicanalyzer) (`TerminalCapture capture <port> <settings.tcs> <out.csv>`). The channel names in the `.tcs` files are `FFC<pin>_<pad>`, e.g. `FFC8_P11`.

| Script | Does |
|---|---|
| `summarize.py <csv> <hz>` | per channel: % high, edge count, most common pulse widths |
| `timeline.py <csv> <hz> <gap> <ch,ch>` | bursts of activity per channel (what happens when) |
| `uart.py <csv> <hz> <baud> <ch>` | decodes a UART line (8N1) into framed messages |
| `spi.py <csv> [rise\|fall] [offset]` | decodes CS-framed SPI transfers (CS = P11, SCK = P10, MOSI = P9) |
| `frame2png.py <csv> <out.png>` | rebuilds the 32×32 frame from the 7 transfers (skips damaged packets) |
| `loopscan.py <dir>` | scans a folder of captures for unusual activity (used in the brightness hunt) |
| `gif32.py <in.gif> [out.gif] [--crop x,y,size] [--max-frames N] [--preview p.png] [--info]` | converts any animated GIF into a small 32×32 GIF for the panel: square crop (centre by default), area-average or `--nearest` scaling, frame thinning that keeps the duration, ≤255 colours, real LZW. No dependencies |
| `make_city_gifs.py [dir]` | the twelve city animations: two Soviet panel blocks (random window switching, seamless loops), a snowy street, and the cyberpunk scenes, incl. code rain with a word in the middle (`data_rain_sl(out, word=…)`, letters in `SL`) |
| `contact_sheet.py out.png <frame> a.gif …` | a contact sheet of 32×32 GIFs (5 per row) for checking a set |
| `make_starter_gifs.py` | regenerates the four starter GIFs in `../gifs/` (includes a tiny GIF encoder) |
| `grab.py <ip> <password> <screen\|-> <out.png>` | grabs the live frame from a running device |

`capture-settings/`:
- `overview_1MHz` (all 10 lines, 61 ms);
- `detail_100MHz_P11fall` (one transfer at 100 MS/s);
- `frame_100MHz_burst` (CS/SCK/MOSI only, deep enough for a whole frame);
- `headers_burst`;
- `loop_100kHz`.

Try it on the samples:

```bash
python3 tools/summarize.py captures/static_overview_1MHz.csv 1000000
python3 tools/uart.py captures/static_overview_1MHz.csv 1000000 115200 FFC7_RX0
python3 tools/frame2png.py captures/static_frame.csv /tmp/frame.png
python3 tools/spi.py captures/red_bright_max.csv | tail -3     # brightness 0x1E in the last transfer
```

At 100 MS/s the stock ~33 MHz clock is at the edge: now and then a clock is missed, and that packet is bit-shifted (the decoders flag or skip it).
