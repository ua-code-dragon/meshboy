# DOTS

«Точки». The game known from squared school paper: red and blue put dots in turn
and try to surround the dots of the other colour. Play with the program or with a
friend over the radio.

| English | Українська |
|---|---|
| ![Dots with the program, English](../../firmware/main/docs/sim-screens/en/dots.gif) | ![Dots with the program, Ukrainian](../../firmware/main/docs/sim-screens/uk/dots.gif) |

*A game with the program. The ring shows where the finger touches the screen.
Captured in the computer simulator.*

## Rules

The rules are simplified to fit the screen and the radio. The grid has 12 × 12
points, and the game starts from a cross of four dots in the centre.

- A dot that closes a chain of its colour around dots of the other colour
  captures them. Chain dots touch in any of the 8 directions; the edge of the
  board is not a wall. Each captured dot is a point.
- The captured area is shaded in the capturer's colour. Nothing inside it can be
  played, used in a chain or captured again.
- An area closed with nothing of the other colour inside stays open. A dot put
  into it is captured at once, unless that dot captures something itself.
- PASS skips a turn. Two passes in a row, or a full board, end the game; more
  points wins.

There is no "grounding" rule. A dot captured once stays captured, even when a
bigger chain later surrounds its area.

## Controls

| | Touch | Keys |
|---|---|---|
| Choose a point | tap it | arrows |
| Put the dot | tap it again | ENTER |
| Drop the choice | choose another point | BACK |
| Light or dark paper | the button at the top | |

The buttons beside the board, PASS among them, need the touch screen.

## The program

| Level | How it plays |
|---|---|
| EASY | captures when it can |
| MEDIUM | also stops most of your captures |
| HARD | stops them all and looks one move ahead |

Red moves first. The program answers a pass with a pass when it is not behind. A
move took it 3 and 12 milliseconds on our two devices.

## With a friend

The one who accepts the invitation chooses the colour and goes first. How to
invite, SYNC and GIVE UP: [Playing with a friend](README.md#playing-with-a-friend).

## Screens

| | English | Українська |
|---|---|---|
| Light paper | ![Light paper, English](../../firmware/main/docs/sim-screens/en/dots.png) | ![Light paper, Ukrainian](../../firmware/main/docs/sim-screens/uk/dots.png) |
| Dark paper | ![Dark paper, English](../../firmware/main/docs/sim-screens/en/dots_dark.png) | ![Dark paper, Ukrainian](../../firmware/main/docs/sim-screens/uk/dots_dark.png) |
| With a friend | ![With a friend, English](../../firmware/main/docs/sim-screens/en/dots_friend.png) | ![With a friend, Ukrainian](../../firmware/main/docs/sim-screens/uk/dots_friend.png) |

## Inside

- The whole position takes 56 bytes on the air.
- Rules and program: [`dots.c`](../../firmware/main/src/core/dots.c).

## State

Two devices played a whole game over the radio by themselves on 2026-12-21: 140
moves in 34 minutes until the board was full, 10:5 on both, no failed message.
Dots has not been played by hand on the devices yet (M8, M9 and R7 in the
[checklist](../../firmware/main/docs/ACCEPTANCE.md)).

[All games](README.md)
