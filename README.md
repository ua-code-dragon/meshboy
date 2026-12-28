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

## Screens

The screen text is English or Ukrainian, chosen when the firmware is built.

| | English | Українська |
|---|---|---|
| Start | ![Start screen, English](firmware/main/docs/sim-screens/en/splash.png) | ![Start screen, Ukrainian](firmware/main/docs/sim-screens/uk/splash.png) |
| Chat | ![Chat, English](firmware/main/docs/sim-screens/en/chat.png) | ![Chat, Ukrainian](firmware/main/docs/sim-screens/uk/chat.png) |
| Writing a message | ![Keyboard, English](firmware/main/docs/sim-screens/en/keyboard.png) | ![Keyboard, Ukrainian](firmware/main/docs/sim-screens/uk/keyboard.png) |
| Games | ![List of games, English](firmware/main/docs/sim-screens/en/games.png) | ![List of games, Ukrainian](firmware/main/docs/sim-screens/uk/games.png) |
| Settings | ![Settings, English](firmware/main/docs/sim-screens/en/config.png) | ![Settings, Ukrainian](firmware/main/docs/sim-screens/uk/config.png) |

| Writing to a friend | Checkers with a friend over the radio |
|---|---|
| ![A message is typed, sent and answered](firmware/main/docs/sim-screens/en/chat.gif) | ![An invitation is accepted and the game begins](firmware/main/docs/sim-screens/en/friend.gif) |

*Screens of the [main firmware](firmware/main/README.md), captured in the computer
simulator, which runs the code of the firmware. The names and messages are
examples; waiting for the radio is shown faster than it is.*

[All screens in both languages](docs/SCREENS.md)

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
| [Battery power](#power-supply) | Parts chosen: two 18650 cells and a power-bank module. No test is recorded yet |
| Enclosure | Planned |

See [all stages](docs/PROJECT.md#stages-and-status).

## Implemented games

| | |
|---|---|
| [**SIGNAL RUN**](docs/games/signal-run.md) «Сигнал», 1 player<br>Fly a courier drone through the caves to the relay mast. Shoot drones, bomb jammers, dodge rockets. | [**BRICK BREAKER**](docs/games/brick-breaker.md) «Блоки», 1 player<br>Break all the bricks with the ball. Random stages, two kinds of bonuses. |
| ![SIGNAL RUN](firmware/main/docs/sim-screens/en/signal_run.gif) | ![BRICK BREAKER](firmware/main/docs/sim-screens/en/bricks.gif) |
| [**CHECKERS 100**](docs/games/checkers-100.md) «Шашки», 1 or 2 players<br>International draughts, 10 × 10 cells, with the program or with a friend. | [**DOTS**](docs/games/dots.md) «Точки», 1 or 2 players<br>Surround the dots of the other colour, with the program or with a friend. |
| ![CHECKERS 100](firmware/main/docs/sim-screens/en/checkers.gif) | ![DOTS](firmware/main/docs/sim-screens/en/dots.gif) |

The program plays checkers and dots at three levels. With a friend, the moves
travel over the radio, and the chat keeps working during the game.

Rules, controls and screens in both languages: [Games](docs/games/README.md).

## Hardware

| Part | Role |
|---|---|
| [Elecrow CrowPanel Pico HMI 3.5"](docs/HARDWARE.md#crowpanel-pico-hmi-35): RP2040, 480×320 touchscreen | Screen, controls, games, chat |
| [Elecrow ThinkNode M2](docs/HARDWARE.md#thinknode-m2): ESP32-S3, SX1262 | LoRa radio with Meshtastic |
| [AD KEY module](docs/HARDWARE.md#ad-key-module), five buttons | Game controls |
| [Two 18650 cells and a power-bank module](docs/HARDWARE.md#power-supply) on the FM5324HJ1 chip | Battery power |

Read the [safety rules](docs/HARDWARE.md#safety) before connecting anything.

## Power supply

Two 18650 lithium-ion cells in parallel (**1S2P**) feed a power-bank module built
on the **FM5324HJ1** chip. The module charges the cells and makes the 5 V for the
device.

```text
USB charger, 5 V ──> power-bank module, FM5324HJ1 ──> 5 V, up to 2.4 A ──> Meshboy
                               │
                     two 18650 cells, 1S2P
```

| | |
|---|---|
| Cells | Two in parallel: the voltage of one cell, twice the capacity |
| Charging | From 5 V, up to 2 A, to 4.2 V |
| Output | 5 V, up to 2.4 A |
| Battery empty | The chip stops at 2.9 V |
| Small load | Below about 80 mA the chip switches the output off after half a minute |

The numbers are from the datasheet of the chip, not measured on our module. It
has to pass tests with a dummy load before the boards are connected; until then
each board has its own USB supply. Details, open questions and the tests:
[Power supply](docs/HARDWARE.md#power-supply).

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

## Future improvements

- **GPS receiver.** It will set the clock by itself, since the device does not
  keep the time without power, and let friends share their position over the
  radio.
- **Microphone and voice messages.** We plan to develop our own codec with very
  high compression and to send short recorded voice messages over Meshtastic. The
  radio carries only about 1 kbit a second, so speech has to become very small.
- **More games for two:** Go and Battleship, and a brick breaker challenge on the
  same stages.

What is known so far and what has to be solved:
[Future improvements](docs/PROJECT.md#future-improvements).

## Repository

| Path | Contents |
|---|---|
| [`docs/`](docs/README.md) | Project documentation: [games](docs/games/README.md), [all screens](docs/SCREENS.md), hardware, [links to vendor documents and datasheets](docs/REFERENCES.md) |
| [`firmware/main/`](firmware/main/README.md) | Main firmware: settings, chat, games |
| [`firmware/crowpanel_diag/`](firmware/crowpanel_diag/README.md) | Diagnostic firmware for the CrowPanel, with its tests, art and documents |
| [`Makefile`](Makefile) | All tools and downloadable libraries with their versions, build and test commands |

Libraries are not stored here. `make deps` downloads them.

## Licence

Meshboy is released under the [Apache License 2.0](LICENSE). Work by others keeps
its own licence, see [THIRD_PARTY.md](docs/THIRD_PARTY.md).

Meshboy is not connected with Bethesda, Nintendo or Meshtastic LLC.
