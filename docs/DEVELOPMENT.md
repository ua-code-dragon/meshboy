# Development

The project is developed on macOS. All tools, libraries, versions and download
addresses are listed in the [Makefile](../Makefile). Run `make help` for the
list of commands.

## First build

```bash
make tools
```

```bash
make deps
```

```bash
make firmware
```

```bash
make test
```

`make tools` uses Homebrew and needs Xcode Command Line Tools. On another system,
install the tools named in the Makefile by hand. Linux has not been tested.

These two build and test the diagnostic firmware. For the main firmware:

```bash
make main
```

```bash
make test-main
```

`make flash-main` loads it, in the same way as below.

## What gets downloaded

| Library | Version | Where it goes |
|---|---|---|
| Raspberry Pi Pico SDK, with TinyUSB | 2.3.1 | `deps/pico-sdk` |
| picotool, fetched by the SDK during the build | 2.3.1 | `deps/picotool` |
| FatFs, from arduino-pico 6.4.0 | R0.15 | `firmware/crowpanel_diag/third_party/fatfs` |
| CrowPanel vendor files, optional, about 330 MB | `d6c529b` | `deps/crowpanel-vendor` |

Git ignores all of these. The SDK and vendor files are pinned to a commit, the
FatFs files to a SHA-256. If `PICO_SDK_PATH` is set, or a `pico-sdk` folder is
next to the repository, that copy is used and nothing is downloaded.

## Loading the firmware

1. Unplug the CrowPanel. Hold **BOOT** and plug in USB-C port **J14**. The drive
   `RPI-RP2` appears.
2. Run `make flash`, or copy `firmware/crowpanel_diag/build/meshboy_diag.uf2` to
   the drive.

Boot messages appear on USB-C port **J15** (115200 baud). Recovery, serial
commands and every test screen are described in the
[firmware README](../firmware/crowpanel_diag/README.md).

## Screen language

Both firmwares show English unless you ask for Ukrainian when building:

```bash
MESHBOY_LANG=uk make main
```

```bash
MESHBOY_LANG=uk make firmware
```

`make main MESHBOY_LANG=uk` works too. Only the chosen language goes into the
UF2; a plain `make main` builds English again. The language is part of the build
ID, so the two builds have different IDs; the status page and the USB boot
message say which language a board runs.

The USB console, the reports and the files written to the SD card stay in English
in both builds, because scripts and tests read them.

All screen texts are in two tables, one file per language:

| Files | Texts |
|---|---|
| `firmware/crowpanel_diag/src/lang/en.h`, `uk.h` | test pages, used by both firmwares |
| `firmware/main/src/lang/mb_en.h`, `mb_uk.h` | chat, people, games, communicator settings |

The rules for changing a text are at the top of `en.h`: the same keys and printf
conversions in every language, and no more room than the screen has (the note
`max N` on an English line gives the room in letters). `make test-lang` checks
the tables, and the UI simulations run in both languages and report text that
is clipped, cut short by its buffer, missing from the font or left in English.

To add a language: copy `uk.h` and `mb_uk.h`, translate them, and add the code to
`LANGS` in the [Makefile](../Makefile) and in
`firmware/crowpanel_diag/cmake/lang.cmake`, to `lang.h`, `mb_lang.h`, the two
simulation Makefiles and `tools/check_lang.py`. Letters the font does not have
yet go into `RANGES` in `tools/gen_font.py`, then `make font`.

## Build ID

Every build shows an ID such as `MESHBOY-DIAG-0.1.0-9c45ed026c`. The last part is
calculated from the source files, so the same sources always give the same ID
and, with the same compiler, an identical UF2. Check that the ID on the boot
screen matches the build you meant to load.

## Tests

| Command | What it does |
|---|---|
| `make test-unit` | 2827 checks of the code that does not need hardware: buttons, calibration, text editing, SD checks, game |
| `make test-sim` | Runs the real screens on the computer with simulated touch and buttons, 51 checks, once in English and once in Ukrainian. Saves 46 screenshots each to `tests/sim/out` and `tests/sim/out-uk`, and fails on text that does not fit or is left in English |
| `make test-lang` | Checks the screen text tables of both firmwares: the same keys and printf formats in every language, every letter in the font, room on the screen |

Neither replaces a test on the board. Record bench results in the
[acceptance matrix](../firmware/crowpanel_diag/docs/ACCEPTANCE_MATRIX.md).

## Generated files

These files are committed, so a normal build does not need the extra tools:

| Files | Made from | Command |
|---|---|---|
| `src/gfx/img_mascot_*.c` | `assets/mascot_kozak.svg`, used now | `make art-svg`, needs ImageMagick 7 |
| the same files | `assets/mascot_kozak.png`, or another picture | `make art-png`, needs ImageMagick 7 |
| `src/gfx/font_unifont.c` | GNU Unifont from the vendor files | `make font` |
| `firmware/main/docs/sim-screens/en`, `uk`: screenshots and animations | the pages and games of the main firmware, running in the simulator | `make screens` |

### Screenshots and animations

```bash
make screens
```

This plays a scenario through the real pages, games and radio protocol of the
main firmware, with simulated touch, keys and radios, once in English and once in
Ukrainian. It writes 27 PNG and 7 GIF files for each language and stops if a text
does not fit or is left in English. The same sources give the same files. Run it
after changing a page, a text or a game, look at the result and commit it with the
change.

The scenario is
[`docs_screens.c`](../firmware/main/tests/sim/docs_screens.c): what is tapped and
typed, the names, and which moments become a picture. The GIF writer is
[`gif.h`](../firmware/main/tests/sim/gif.h); no other tool is needed. In the
animations a ring shows the finger, and waiting for the radio is shown 8 to 10
times faster than it is.

### Changing the mascot

Both ways write the same two files, so the last command used wins:

```bash
make art-svg ART_SVG=assets/new.svg
```

```bash
make art-png ART_PNG=assets/new.png
```

Then run `make firmware test`. How to prepare the picture, choose its size and
check the result is described in the
[art guide](../firmware/crowpanel_diag/assets/README.md).

## Rules

- Take pins and voltages from a schematic or a measurement, and note the source
  in `src/board.h` and the pin matrix.
- Put logic that does not need hardware in `src/core/` and cover it with tests.
- Keep new libraries out of git: add them to the Makefile with a fixed version.
- Never commit channel keys or `meshtastic --info` output.
