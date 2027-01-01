# pico-atari

[En español](README.es.md)

The Atari 2600, 5200 and 7800 on an RP2350, for pico-bootLoader: three programs, one for each console.

<img src="docs/atari2600.png" width="400"> <img src="docs/atari5200.png" width="400"> <img src="docs/atari7800.png" width="400"> 

## Hardware

A **Waveshare RP2350-PiZero** (HW_CONFIG 7) with 8 MB of PSRAM soldered on, with [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). It is the only board it has been tried on. The code also compiles for Frank's HSTX boards, where nobody has tried it yet.

The picture goes to HDMI, or to an ILI9341 panel when one is connected: [wiring and touch](https://github.com/SolverTwins/pico-bootLoader-extra/blob/main/docs/SCREEN.md).

> **Overclock: read this first.** The program runs the RP2350 at 504 MHz and 1.70 V. That voltage is far outside its specification and can damage the board in the long run. Not every chip starts at that speed. And not every screen shows the picture: some do it well, on others it shakes or drops out, and some televisions show nothing at all. You use it at your own risk; a heatsink helps with the heat, not with the voltage.

## Version 0.10

- **About**, in the settings: the machine, with games moving on its screen, and who made each part. The idea and the style are Frank Hoedemakers'.

**It has not been tried on a board yet**, only on a PC and, some programs, in a simulator of the board. The version before it is in the branch `v0.9.6`.

## Installing

1. Set up the card with [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader).
2. The easy way is the complete package of [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra/releases): it has this program, its picture in the menu, and a script for Windows that copies your own games to their folders.
3. By hand: copy the `.uf2` to `/emu/7` on the card and add its line to `/emu/console.txt`:

```
picoAtari2600;atari2600;Atari 2600
picoAtari5200;atari5200;Atari 5200
picoAtari7800;atari7800;Atari 7800
```

## Files on the card

| Program | Cartridges | Also needed |
|---|---|---|
| `picoAtari2600` | `/roms/A2600` (`.a26`, `.bin`) | |
| `picoAtari5200` | `/roms/A5200` (`.a52`, `.bin`, `.car`) | `/BIOS/5200.rom` if you have it. Without it a small one of our own is used, and not every game runs |
| `picoAtari7800` | `/roms/A7800` (`.a78`) | |

A cartridge may be in a `.zip`.

## Controls

| Pad | Atari |
|---|---|
| D-pad | Joystick |
| A, B | Fire buttons |
| START, SELECT | 2600 and 7800: Reset and Select. 5200: Start and Star |
| SELECT + START | Settings, and leaving the game |
| START + A | Pictures per second |

## State

On a PC a few cartridges of each were looked at, and in a simulator of the RP2350-PiZero the three programs start a game. Nobody has reported from a real board yet.

## Something wrong?

[Open an issue](https://github.com/SolverTwins/pico-atari/issues/new/choose) and say which game, what happens and what START + A shows. Every program has its own list, so a fault can be followed one game at a time.

## Building

```sh
./prepare.sh        # once: fetches pico_shared, pico_lib and tusb_xinput and applies patches/
for n in 2600 5200 7800; do rm -rf build; PROJECT=picoAtari$n EXTRA_CMAKE_ARGS=-DMACHINE=a$n ./bld.sh -2 -b -c 7; done
```

`PICO_SDK_PATH` and `PICO_PIO_USB_PATH` must be set. Used here: Pico SDK 2.3.1, Pico-PIO-USB `506fd82`, arm-none-eabi-gcc 13.2.1. The `.uf2` for the boot loader comes out in `releases_bl/`.

## Credits and licence

The menu, the settings, the display, the controllers and the SD card code are **Frank Hoedemakers'** [pico_shared](https://github.com/PicoPlus-devel/pico_shared) and [pico_lib](https://github.com/PicoPlus-devel/pico_lib). Without his work, shared with everybody, this would not exist.

The colours of the TIA, GTIA and MARIA follow MAME's tables.

GPL v3 ([LICENSE](LICENSE)); parts keep the licences of their authors, named in the files. Written with Anthropic Claude. No ROMs, BIOS files or discs are included.
