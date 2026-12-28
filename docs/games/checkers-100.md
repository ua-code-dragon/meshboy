# CHECKERS 100

«Шашки». International draughts on a board of 10 × 10 cells, with 20 men on each
side. Play with the program or with a friend over the radio.

| English | Українська |
|---|---|
| ![Checkers with the program, English](../../firmware/main/docs/sim-screens/en/checkers.gif) | ![Checkers with the program, Ukrainian](../../firmware/main/docs/sim-screens/uk/checkers.gif) |

*A game with the program. The ring shows where the finger touches the screen.
Captured in the computer simulator.*

## Rules

- Men move forward by one cell and capture forward and backward.
- Kings fly: they move and capture along the whole diagonal.
- Capturing is compulsory, and so is the longest capture.
- A man becomes a king only when its move ends on the last row.
- Who has no move left loses.

The game finds a draw by itself:

| Situation | Draw |
|---|---|
| The same position | for the third time |
| Only kings move and nothing is captured | 25 moves of each side |
| One king against three pieces with a king | 16 moves of each side |
| One king against two pieces or fewer with a king | 5 moves of each side |

## Controls

Pieces that can move are framed.

| | Touch | Keys |
|---|---|---|
| Choose a piece | tap it | arrows, then ENTER |
| Move | tap the marked cell | arrows, then ENTER |
| Drop the chosen piece | choose another one | ENTER on it, or BACK |
| Light or dark board | the button at the top | |

LEFT and RIGHT reach every piece and every target. The buttons beside the board
need the touch screen.

## The program

| Level | Looks ahead | Thinks at most |
|---|---|---|
| EASY | 2 half-moves | 1.5 s |
| MEDIUM | 4 half-moves | 3 s |
| HARD | up to 12 half-moves | 6 s |

It thinks on the second core of the RP2040, so the screen and the chat keep
working.

## With a friend

The one who accepts the invitation chooses the colour and goes first. How to
invite, SYNC and GIVE UP: [Playing with a friend](README.md#playing-with-a-friend).
There is no offer of a draw yet.

## Screens

| | English | Українська |
|---|---|---|
| Light board | ![Light board, English](../../firmware/main/docs/sim-screens/en/checkers.png) | ![Light board, Ukrainian](../../firmware/main/docs/sim-screens/uk/checkers.png) |
| Dark board | ![Dark board, English](../../firmware/main/docs/sim-screens/en/checkers_dark.png) | ![Dark board, Ukrainian](../../firmware/main/docs/sim-screens/uk/checkers_dark.png) |
| A piece is chosen | ![Chosen piece, English](../../firmware/main/docs/sim-screens/en/checkers_choose.png) | ![Chosen piece, Ukrainian](../../firmware/main/docs/sim-screens/uk/checkers_choose.png) |
| With a friend | ![With a friend, English](../../firmware/main/docs/sim-screens/en/checkers_friend.png) | ![With a friend, Ukrainian](../../firmware/main/docs/sim-screens/uk/checkers_friend.png) |

## Inside

- The number of possible moves matches the published tables: from the start to
  depth 7, from the position "Woldouby" to depth 8.
- The whole position takes 19 bytes on the air.
- Rules: [`checkers.c`](../../firmware/main/src/core/checkers.c). Program:
  [`ckai.c`](../../firmware/main/src/core/ckai.c).

## State

Two devices played a whole game over the radio by themselves on 2026-12-20: 84
moves in 10 minutes, the same result on both. A game between two people is still
to be recorded (R3 in the [checklist](../../firmware/main/docs/ACCEPTANCE.md)).

[All games](README.md)
