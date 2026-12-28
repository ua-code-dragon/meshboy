# Meshboy main firmware

Firmware for the CrowPanel Pico 3.5" with a ThinkNode M2 as the radio. It has
three modes. The button **MODE** switches between them; so do the tabs at the top
of the screen.

| Mode | What it does |
|---|---|
| **CONFIG** | All tests and calibrations of the [diagnostic firmware](../crowpanel_diag/README.md), plus the button test, the communicator settings, the radio link and wiring help |
| **CHAT** | Messages to everyone or to one person, history with scrolling, list of people |
| **GAMES** | Game menu, invitations. *SIGNAL RUN* and *BRICK BREAKER* for one player; *CHECKERS 100* and *DOTS* against the program or with a friend over the radio |

| | |
|---|---|
| ![Chat](docs/sim-screens/chat.png) | ![Checkers](docs/sim-screens/checkers_pair.png) |
| ![Settings](docs/sim-screens/communicator.png) | ![Games](docs/sim-screens/games.png) |
| ![Dots with a friend](docs/sim-screens/dots.png) | ![Dots with the program](docs/sim-screens/dots_solo.png) |
| ![Brick breaker](docs/sim-screens/bricks.png) | ![Its title](docs/sim-screens/bricks_title.png) |

*Screens from the computer simulator.*

> **Status, 2026-12-20:** tested on the computer and on one CrowPanel. It connects
> to a real ThinkNode, and two devices have exchanged chat messages and
> played a whole game of checkers over the air. Range and long use have not been tested yet. See the
> [bench checklist](docs/ACCEPTANCE.md).

## Start

1. Load it: in the repository root `make main`, then BOOT + USB-C J14, then
   `make flash-main`. Saved touch and AD KEY calibrations of the diagnostic
   firmware are kept and used; its game keys are not. The screens are in English; for Ukrainian build with
   `MESHBOY_LANG=uk make main` ([Screen language](../../docs/DEVELOPMENT.md#screen-language)).
2. Connect the radio: [WIRING.md](docs/WIRING.md).
3. If the buttons are fitted ([wiring](docs/WIRING.md#5-buttons)): *CONFIG → 6
   BUTTONS*, press each one, then ALL THREE WORK.
4. *CONFIG → 10 COMMUNICATOR*: nickname, then SAVE + WRITE TO RADIO. The channel
   and the standard key are already filled in. For a private chat, set your own
   phrase in every device.

### Keys in the games

| Key | Function | In SIGNAL RUN |
|---|---|---|
| K1 | LEFT | bomb |
| K2 | UP | up |
| K3 | DOWN | down |
| K4 | RIGHT | fire |
| K5 | ENTER | start, pause |
| button A | FIRE, in the other games the same as ENTER | start, fire |
| button B | BOMB, in the other games BACK | bomb; on the title: back |

K1–K5 are the keys of the AD KEY module after its calibration (*7 AD KEY*). They
also work in the list of games: the arrows move a frame, ENTER opens. The first
press only shows the frame. The buttons beside a board (NEW GAME, LEVEL, PASS)
need the touch screen.

**KEY SETUP**, in the list of games and on the titles of SIGNAL RUN and BRICK BREAKER, gives any
function to any of K1–K5, A and B. A key that is in use changes places with the
new one, so every function always has a key. Without the buttons, ASSIGN ALL can
be saved after the five AD keys. MODE always switches the modes. The setup is for
the games; elsewhere A is OK and B goes back.

![Key setup](docs/sim-screens/keys.png)

### Buttons

Three buttons between their pin and GND: A on GP6, B on GP7, MODE on GP19
([wiring](docs/WIRING.md#5-buttons), `src/config.h`). Everything also works without
them, by touch and with the AD KEY module.

| Where | A | B |
|---|---|---|
| SIGNAL RUN | start, fire | bomb; on the title: back |
| Brick breaker | start, launch, go on | pause; when paused, on the title and at the end: back |
| List of games | opens the framed button | – |
| Checkers | choose, move | drops the chosen piece; otherwise back |
| Dots | puts the dot | drops the chosen point; otherwise back |
| Chat | write a message | – |
| Text entry | OK, SEND | back, the draft is kept |
| Settings, radio link, wiring, people | – | back |

In the games this is the standard setting, see KEY SETUP above.

**MODE** goes CONFIG → CHAT → GAMES on every page except *6 BUTTONS*. The AD KEY
module reports one key at a time; with A and B you can steer and fire together.
On the test pages of the diagnostic firmware A and B do nothing. A press on the
screensaver only wakes the screen.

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

The board has black and white cells; for a dark one see
[Light and dark boards](#light-and-dark-boards).

International rules: men capture backwards, kings fly, the longest capture is
compulsory, a man is crowned only when the move ends on the last row. Pieces that
can move are framed. Tap a piece, then its destination. With the keys: the arrows
go to the next piece that can move, ENTER chooses it, the arrows go to its
targets, ENTER moves. LEFT and RIGHT reach every one of them. ENTER on the chosen
piece, or BACK, drops it.

With a friend, the one who accepts the invitation chooses the colour and goes
first. The chat works during the game, and leaving the page does not end it.
SYNC asks the other device again if a move seems lost.

### Dots

"Точки": red and blue put dots on a 12 × 12 grid in turn, starting from a cross
of four dots in the centre. Rules, simplified to fit the screen and the radio:

- A dot that closes a chain of its colour around dots of the other colour
  captures them. Chain dots touch in any of the 8 directions; the edge of the
  board is not a wall. Each captured dot is a point.
- The captured area is shaded in the capturer's colour. Nothing inside it can
  be played, used in a chain or captured again.
- An area closed with nothing of the other colour inside stays open. A dot put
  into it is captured at once, unless that dot captures something itself.
- PASS skips a turn. Two passes in a row, or a full board, end the game; more
  points wins.

Tap a free point to choose it, tap it again to put the dot. With the keys: the
arrows move the choice, ENTER puts the dot, BACK drops the choice.

The program has the three levels of checkers: EASY captures when it can, MEDIUM
also stops most of your captures, HARD stops them all and looks one move ahead. It
answers a pass with a pass when it is not behind. LEVEL and PLAY are shared with
checkers; red moves first against the program.

### Brick breaker

"Блоки", for one player, in the way of Breakout: the platform sends the ball up,
every brick breaks at the first hit, and the stage ends with the last brick.

- Every stage is random, its right half a mirror of the left one. There are
  more rows and a faster ball from stage to stage.
- Some bricks drop a bonus; catch it with the platform. Blue with three balls:
  two more balls, up to six. Orange with an arrow: a wide platform for 15
  seconds; it blinks before it ends.
- The place where the ball meets the platform decides the angle: the middle
  sends it straight up, an end far to that side.
- Three lives. One is lost when the last ball falls down.
- Points: 10 for a brick, 50 for a bonus, 100 × stage for a cleared stage.

| | Touch | Keys |
|---|---|---|
| Move the platform | drag anywhere below the header | LEFT, RIGHT |
| Launch, go on, play again | touch and let go | ENTER, FIRE |
| Pause | tap the score at the top | ENTER, BACK |

It does not need the AD KEY module. MODE in the middle of a game pauses it, and
GAMES returns to it; BACK ends it.

### Light and dark boards

The button **LIGHT** / **DARK** at the top of both games shows how the board looks
now; a tap changes it, also in the middle of a game. LIGHT is the default.

| | Checkers | Dots |
|---|---|---|
| LIGHT | black and white cells | white paper, light blue lines |
| DARK | dark green cells | black paper, green lines |

One setting for both games, kept after a restart. It is only for your screen: a
friend you play with keeps their own.

| Light | Dark |
|---|---|
| ![Light checkers board](docs/sim-screens/checkers.png) | ![Dark checkers board](docs/sim-screens/checkers_dark.png) |
| ![Light paper](docs/sim-screens/dots_light.png) | ![Dark paper](docs/sim-screens/dots_dark.png) |

## USB commands

On J14 or J15 (115200): `help` lists them. Besides those of the diagnostic
firmware there are `radio`, `people`, `chat`, `dm`, `log`, `game`, `invite`,
`accept`, `autoplay on` (the device accepts invitations and plays by itself, for
tests with two devices), `pins`, `uarttest`, `tap x y`,
`press a|b|mode|k1..k5` (as if the button or AD key was pressed), `keys` (which key
does what in the games). `invite all dots`
invites to Dots instead of checkers; `game` also shows how long the last Dots
program move took, and the state and the longest frames of the brick breaker.
Keys are never printed.

## Code

| Path | Contents |
|---|---|
| `src/core/` | Logic without hardware: protobuf, Meshtastic client, protocol, delivery, paired sessions, checkers and dots with their programs, brick breaker |
| `src/hal/` | UART1 driver, core 1 worker, the three buttons |
| `src/ui/` | Pages, modes, main loop, USB commands; `gpanel.c` is the side panel both board games share |
| `../crowpanel_diag/src/` | Shared, unchanged: display, touch, SD, ADC, flash, graphics, fonts, test pages, SIGNAL RUN logic, the USB fix (`hal/usb_fix.c`) |
| `tests/` | Unit tests with simulated radios, `bridge/` against the official Meshtastic protobufs, `sim/` UI simulation |

Details: [PROTOCOL.md](docs/PROTOCOL.md).

- Core 0 runs everything except the checkers program, which thinks on core 1.
  The Dots program needs milliseconds and runs on core 0.
- A watchdog guards the start from the first instruction. After a hang the device
  starts again by itself within 20 seconds and shows the step where it had
  stopped; the USB command `boot` repeats it.
- Flash: settings at `0x1FB000`, game keys at `0x1FA000`, next to the records of the
  diagnostic firmware. Written on SAVE and when the board is switched between
  light and dark.
- RAM: 247 of 264 KB in use. The AD KEY sample log is 7424 samples instead of
  8192.

## Tests

`make test-main` in the repository root, about 5 seconds:

| Part | What is checked |
|---|---|
| Logic | 5 410 796 checks. Checkers move counts match the published perft tables (start position to depth 7, "Woldouby" to depth 8). Dots: captures, closed areas and passes set up by hand, 2000 random games whose counts and radio form stay right, each program level beating the one below. Brick breaker: 9000 random stages, bounces and bonuses set up by hand, 800 stages played to the end by a simple player with every state in between checked. Whole paired games of both with up to 25 % lost and 30 % repeated packets and with restarts in the middle |
| Protobufs | 688 checks: the client against the `meshtastic` Python package |
| Screens | 148 checks, 82 screenshots, the three buttons on every kind of page, the games and the key setup with the keys, both boards light and dark, one paired game of checkers played by touch to the end, a paired game of Dots with a capture and two passes, a stage of the brick breaker by touch and a game with the keys, comparing the picture 89 times with one drawn anew; run in English and in Ukrainian, failing on text that does not fit or is left in English |

The radios in these tests are simulated.

## Known limits

- The clock is not kept without power. It is set by hand or taken from the radio.
- Setting the clock by hand does not ask for the date.
- No offer of a draw; the draws of the rules are found automatically.
- One paired game at a time.
- The high scores of SIGNAL RUN and BRICK BREAKER are lost when the device is
  switched off.
- Brick breaker: the bonuses, several balls at once and later stages have no
  recorded check on a device yet. The ball speed (225 px a second, up to 350) is
  settled; it is set by `br_speed()` in `src/core/bricks.c`.
- Dots: no "grounding" rule and no way to agree on the end other than two
  passes. A dot captured once stays captured, even when a bigger chain later
  surrounds its area. On the devices Dots has so far only been played by
  `autoplay`, not by hand.
- A message to someone without Meshboy cannot be read there: other Meshtastic
  apps do not know this protocol.
