# Build notes

`python3 tools/build.py` makes six images in `build/`. Nothing else is written to the board.

| Address | File | What it is |
| --- | --- | --- |
| 0x000000 | bootloader.bin | Espressif's second stage bootloader |
| 0x008000 | partitions.bin | made from `partitions/lemon_pip_16MB.csv` |
| 0x010000 | firmware.bin | the program |
| 0x410000 | ear.bin | `models/ear.tnm` |
| 0x9D0000 | pictures.bin | `assets/lemon.bin`, the moving lemon |
| 0xCC0000 | voice.bin | `assets/voice.bin`, 326 spoken pieces |

The compiler (xtensa-esp-elf 14.2.0_20251107) and the libraries (arduino-esp32 3.3.5, ESP-IDF 5.5) are fixed and checked by SHA-256. The Arduino core itself is not used.

**Without a board.** `python3 tools/build.py test` runs the clock, the command step, the pictures and the settings on your computer. The last line of the talk test is a score, not a pass mark: it counts sentences written to be hard. `tools/film.c` plays a list of commands on the same code and writes pictures and sound.

**USB.** The board prints what it hears and does as text lines. You can type to it, for example `SAY set a timer for ten minutes`, `STATE` or `TAP`.

**Other files.** `tools/make_assets.py` draws the letters, `tools/voice/make_voice.py` makes the spoken pieces with Kokoro.
