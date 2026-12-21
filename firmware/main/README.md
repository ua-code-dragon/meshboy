# Meshboy main firmware

Firmware for the CrowPanel Pico 3.5" with a ThinkNode M2 as the radio. It has
three modes. The **mode button** switches between them; so do the tabs at the top
of the screen.

| Mode | What it does |
|---|---|
| **CONFIG** | All tests and calibrations of the [diagnostic firmware](../crowpanel_diag/README.md), plus the mode button, the communicator settings, the radio link and wiring help |
| **CHAT** | Messages to everyone or to one person, history with scrolling, list of people |
| **GAMES** | Game menu, invitations. *SIGNAL RUN* for one player; *CHECKERS 100* against the program or with a friend over the radio |

| | |
|---|---|
| ![Chat](docs/sim-screens/chat.png) | ![Checkers](docs/sim-screens/checkers_pair.png) |
| ![Settings](docs/sim-screens/communicator.png) | ![Games](docs/sim-screens/games.png) |

*Screens from the computer simulator.*

> **Status, 2026-12-20:** tested on the computer and on one CrowPanel. It connects
> to a real ThinkNode, and two devices have exchanged chat messages and
> played a whole game of checkers over the air. Range and long use have not been tested yet. See the
> [bench checklist](docs/ACCEPTANCE.md).

## Start

1. Load it: in the repository root `make main`, then BOOT + USB-C J14, then
   `make flash-main`. Saved touch, AD KEY and game key settings of the diagnostic
   firmware are kept and used. The screens are in English; for Ukrainian build with
   `MESHBOY_LANG=uk make main` ([Screen language](../../docs/DEVELOPMENT.md#screen-language)).
2. Connect the radio: [WIRING.md](docs/WIRING.md).
3. *CONFIG → 6 MODE BUTTON*: press the button, then SAVE.
4. *CONFIG → 10 COMMUNICATOR*: nickname, then SAVE + WRITE TO RADIO. The channel
   and the standard key are already filled in. For a private chat, set your own
   phrase in every device.

### Mode button

The firmware finds the pin itself. It reads GP2, 3, 6, 7, 19, 20, 21, 27 and 28
with the internal pull-up and pull-down and waits for one of them to change. A
button to GND, to 3V3 or on a module with a resistor is recognised. No pin is
driven. Until a pin is saved, a press on any of them switches the mode.

### Chat

Marks on your own messages:

| Mark | Meaning |
|---|---|
| waiting | in the queue: no radio, or the airtime limit |
| ↑ sent | given to the radio |
| ✓ on the air | another radio confirmed or repeated it |
| ✓ at the other radio | it arrived there, but its Meshboy did not confirm: switched off, or not a Meshboy |
| ✓✓ received | the recipient's Meshboy has it (addressed messages only) |
| ✗ | not delivered, with the reason |

Tap a message to answer its author. The last 80 messages are kept, in RAM: they
are lost when the device is switched off.

### Checkers 100

International rules: men capture backwards, kings fly, the longest capture is
compulsory, a man is crowned only when the move ends on the last row. Pieces that
can move are framed. Tap a piece, then its destination. The AD keys work too: UP
and DOWN choose, FIRE confirms, BOMB goes back.

With a friend, the one who accepts the invitation chooses the colour and goes
first. The chat works during the game, and leaving the page does not end it.
SYNC asks the other device again if a move seems lost.

## USB commands

On J14 or J15 (115200): `help` lists them. Besides those of the diagnostic
firmware there are `radio`, `people`, `chat`, `dm`, `log`, `game`, `invite`,
`accept`, `autoplay on` (the device accepts invitations and plays by itself, for
tests with two devices), `pins`, `uarttest`, `tap x y`. Keys are never printed.

## Code

| Path | Contents |
|---|---|
| `src/core/` | Logic without hardware: protobuf, Meshtastic client, protocol, delivery, paired sessions, checkers, its program |
| `src/hal/` | UART1 driver, core 1 worker, mode button |
| `src/ui/` | Pages, modes, main loop, USB commands |
| `../crowpanel_diag/src/` | Shared, unchanged: display, touch, SD, ADC, flash, graphics, fonts, test pages, SIGNAL RUN logic, the USB fix (`hal/usb_fix.c`) |
| `tests/` | Unit tests with simulated radios, `bridge/` against the official Meshtastic protobufs, `sim/` UI simulation |

Details: [PROTOCOL.md](docs/PROTOCOL.md).

- Core 0 runs everything except the checkers program, which thinks on core 1.
- A watchdog guards the start from the first instruction. After a hang the device
  starts again by itself within 20 seconds and shows the step where it had
  stopped; the USB command `boot` repeats it.
- Flash: settings at `0x1FB000`, next to the records of the diagnostic firmware.
  Written only on SAVE.
- RAM: 240 of 264 KB in use. The AD KEY sample log is 7424 samples instead of
  8192.

## Tests

`make test-main` in the repository root, about 5 seconds:

| Part | What is checked |
|---|---|
| Logic | 1 009 733 checks. Checkers move counts match the published perft tables (start position to depth 7, "Woldouby" to depth 8). Whole paired games with up to 25 % lost and 30 % repeated packets and with restarts in the middle |
| Protobufs | 686 checks: the client against the `meshtastic` Python package |
| Screens | 58 checks, 45 screenshots, one paired game played by touch to the end; run in English and in Ukrainian, failing on text that does not fit or is left in English |

The radios in these tests are simulated.

## Known limits

- The clock is not kept without power. It is set by hand or taken from the radio.
- Setting the clock by hand does not ask for the date.
- No offer of a draw; the draws of the rules are found automatically.
- One paired game at a time.
- A message to someone without Meshboy cannot be read there: other Meshtastic
  apps do not know this protocol.
