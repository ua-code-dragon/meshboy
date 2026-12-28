# Meshboy

**A portable gaming and communication device for children, made to help them cope
with stress during the war in Ukraine.**

Meshboy is a handheld with a touchscreen, real buttons and a long-range radio.
Children will be able to play games, alone or with a friend, and write to each
other in Ukrainian with no Internet, phone or mobile network. Messages travel
from device to device over a LoRa radio mesh built on
[Meshtastic](https://meshtastic.org/).

Meshboy is developed by students of Kyiv KPI (National Technical University of
Ukraine "Igor Sikorsky Kyiv Polytechnic Institute") for participation in
[EPICS in IEEE](https://epics.ieee.org/about/).

The developers were inspired by the features of two famous devices: the Pip-Boy
from Fallout, a personal terminal that is always at hand, and the Nintendo
Game Boy, a simple handheld you switch on and play.

| | |
|---|---|
| ![Boot screen with the mascot](firmware/crowpanel_diag/docs/sim-screens/splash.png) | ![Main menu](firmware/crowpanel_diag/docs/sim-screens/00_menu.png) |
| ![SIGNAL RUN game](firmware/crowpanel_diag/docs/sim-screens/game_play.png) | ![On-screen keyboard](firmware/crowpanel_diag/docs/sim-screens/16_keyboard.png) |

*Screens of the current firmware, captured in the computer simulator.*

## Status

The project is at an early stage. There is no finished device yet.

| Part | State |
|---|---|
| Diagnostic firmware for the display board: screen, touch, buttons, SD card, Ukrainian and Latin keyboard | Ready, tested on a computer. Bench tests are still to be done |
| [Main firmware](firmware/main/README.md) with three modes: settings, chat, games | Working on two devices: settings, chat over the radio. Range and long use are still to be tested |
| Games: *SIGNAL RUN*, 100-cell checkers against the program or with a friend | Playable. A whole game between two devices over the radio has been played |
| *Dots* ("Точки"), against the program or with a friend | Playable. Two devices played a whole game over the radio by themselves; not yet played by hand on the devices |
| *Brick breaker* ("Блоки"), one player, random levels | Playable by touch or with the keys. Runs on both devices; the full check by hand is still open |
| More games for two: Go, Battleship | Planned |
| Battery power and enclosure | Planned |

See [all stages](docs/PROJECT.md#stages-and-status).

## Hardware

| Part | Role |
|---|---|
| [Elecrow CrowPanel Pico HMI 3.5"](docs/HARDWARE.md#crowpanel-pico-hmi-35): RP2040, 480×320 touchscreen | Screen, controls, games, chat |
| [Elecrow ThinkNode M2](docs/HARDWARE.md#thinknode-m2): ESP32-S3, SX1262 | LoRa radio with Meshtastic |
| [AD KEY module](docs/HARDWARE.md#ad-key-module), five buttons | Game controls |

Read the [safety rules](docs/HARDWARE.md#safety) before connecting anything.

## Quick start

On macOS with [Homebrew](https://brew.sh):

```bash
make tools
```

```bash
make firmware
```

```bash
make test
```

These commands build the diagnostic firmware. `make main`, `make test-main` and
`make flash-main` do the same for the main firmware.

The screens are in English. For Ukrainian, build with `MESHBOY_LANG=uk`, for
example `MESHBOY_LANG=uk make main`; see
[Screen language](docs/DEVELOPMENT.md#screen-language).

`make firmware` also downloads the libraries it needs. To load the firmware, hold
**BOOT** while plugging in USB-C port J14 of the CrowPanel, then run:

```bash
make flash
```

`make help` lists all commands. More in [DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Repository

| Path | Contents |
|---|---|
| [`docs/`](docs/README.md) | Project documentation, including [links to vendor documents and datasheets](docs/REFERENCES.md) |
| [`firmware/main/`](firmware/main/README.md) | Main firmware: settings, chat, games |
| [`firmware/crowpanel_diag/`](firmware/crowpanel_diag/README.md) | Diagnostic firmware for the CrowPanel, with its tests, art and documents |
| [`Makefile`](Makefile) | All tools and downloadable libraries with their versions, build and test commands |

Libraries are not stored here. `make deps` downloads them.

## Licence

Meshboy is released under the [Apache License 2.0](LICENSE). Work by others keeps
its own licence, see [THIRD_PARTY.md](docs/THIRD_PARTY.md).

Meshboy is not connected with Bethesda, Nintendo or Meshtastic LLC.
