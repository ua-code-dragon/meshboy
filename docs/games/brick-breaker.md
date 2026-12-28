# BRICK BREAKER

«Блоки». For one player, in the way of Breakout: the platform sends the ball up,
every brick breaks at the first hit, and the stage ends with the last brick.

| English | Українська |
|---|---|
| ![Brick breaker, English](../../firmware/main/docs/sim-screens/en/bricks.gif) | ![Brick breaker, Ukrainian](../../firmware/main/docs/sim-screens/uk/bricks.gif) |

*Captured in the computer simulator.*

## How to play

- Every stage is random, its right half a mirror of the left one. There are more
  rows and a faster ball from stage to stage.
- The place where the ball meets the platform decides the angle: the middle sends
  it straight up, an end far to that side.
- Some bricks drop a bonus. Catch it with the platform:
  - blue with three balls: two more balls, up to six;
  - orange with an arrow: a wide platform for 15 seconds. It blinks before it
    ends.
- There are three lives. One is lost when the last ball falls down.

## Points

| For | Points |
|---|---|
| Brick | 10 |
| Bonus caught | 50 |
| Stage cleared | 100 × stage |

## Controls

| | Touch | Keys |
|---|---|---|
| Move the platform | drag anywhere below the header | LEFT (K1), RIGHT (K4) |
| Launch, go on, play again | touch and let go | ENTER (K5), FIRE (A) |
| Pause | tap the score at the top | ENTER (K5), BACK (B) |

The AD KEY module is not needed. MODE in the middle of a game pauses it, and
GAMES returns to it; BACK ends it.

## Screens

| | English | Українська |
|---|---|---|
| Title | ![Title, English](../../firmware/main/docs/sim-screens/en/bricks_title.png) | ![Title, Ukrainian](../../firmware/main/docs/sim-screens/uk/bricks_title.png) |
| Three balls and the wide platform | ![Both bonuses, English](../../firmware/main/docs/sim-screens/en/bricks.png) | ![Both bonuses, Ukrainian](../../firmware/main/docs/sim-screens/uk/bricks.png) |
| Stage cleared | ![Stage cleared, English](../../firmware/main/docs/sim-screens/en/bricks_clear.png) | ![Stage cleared, Ukrainian](../../firmware/main/docs/sim-screens/uk/bricks_clear.png) |

## Inside

- 50 frames a second. The ball flies 225 pixels a second in stage 1, about 9 more
  in each next stage and never more than 350.
- 12 columns, 3 or 4 rows at first and up to 8 later. About one brick in five
  holds a bonus.
- A stage depends only on a starting number and on the number of the stage. Two
  devices with the same starting number get the same stages; this is meant for
  the planned challenge between two players.
- Rules: [`bricks.c`](../../firmware/main/src/core/bricks.c). Page:
  [`page_bricks.c`](../../firmware/main/src/ui/page_bricks.c).

## State

Runs on both devices, and the speed of the ball was approved on them. On the
devices the bonuses, several balls at once and later stages are still to be
checked by hand (M12 in the [checklist](../../firmware/main/docs/ACCEPTANCE.md)).
The high score is lost when the device is switched off.

[All games](README.md)
