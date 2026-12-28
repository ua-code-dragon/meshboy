# SIGNAL RUN

«Сигнал». A cave flyer for one player, in the style of the arcade games of the
early 1980s. Fly the courier drone through the caves to the relay mast at the end
of each stage.

| English | Українська |
|---|---|
| ![Flight to the relay, English](../../firmware/main/docs/sim-screens/en/signal_run.gif) | ![Flight to the relay, Ukrainian](../../firmware/main/docs/sim-screens/uk/signal_run.gif) |

*The end of the first stage. Captured in the computer simulator.*

## How to play

- The cave moves by itself. Steer up and down and do not touch the rock.
- Fly past the relay mast to clear the stage.
- **Drones** float up and down in the cave. Shoot them.
- **Jammers** are towers on the ground. Bomb them.
- **Rockets** stand on the ground and take off when you come near. Shoot them,
  bomb them or fly around them.
- There are three lives.
- Every next stage is longer and its cave narrower. From stage 2 there are
  especially narrow parts.

## Points

| For | Points |
|---|---|
| Rocket on the ground | 50 |
| Jammer | 100 |
| Rocket in flight | 150 |
| Drone | 200 |
| Relay reached | 1000 × stage |

## Controls

The game needs the AD KEY module, calibrated once in *CONFIG → 7 AD KEY*.

| Function | AD KEY | Buttons, when fitted |
|---|---|---|
| Up | K2 | |
| Down | K3 | |
| Fire | K4 | A |
| Bomb | K1 | B |
| Pause, go on | K5 | |

The AD KEY module reports one key at a time, so the drone fires by itself:
**AUTO-FIRE** on the title page is on at first. **KEY SETUP** there changes the
keys.

## Screens

| | English | Українська |
|---|---|---|
| Title | ![Title, English](../../firmware/main/docs/sim-screens/en/signal_run_title.png) | ![Title, Ukrainian](../../firmware/main/docs/sim-screens/uk/signal_run_title.png) |
| Flight | ![Flight, English](../../firmware/main/docs/sim-screens/en/signal_run.png) | ![Flight, Ukrainian](../../firmware/main/docs/sim-screens/uk/signal_run.png) |
| Stage cleared | ![Stage cleared, English](../../firmware/main/docs/sim-screens/en/signal_run_clear.png) | ![Stage cleared, Ukrainian](../../firmware/main/docs/sim-screens/uk/signal_run_clear.png) |

## Inside

- 25 frames a second. The cave moves 4 pixels a frame.
- The first stage is 2800 pixels long, about half a minute of flight; each next
  one is 400 pixels longer.
- The free height of the cave is at least 150 pixels in stage 1. It shrinks by 14
  a stage and never goes below 72.
- The caves are generated, not stored.
- Rules: [`game.c`](../../firmware/crowpanel_diag/src/core/game.c), shared with the
  diagnostic firmware. Page:
  [`page_signal_run.c`](../../firmware/main/src/ui/page_signal_run.c).

## State

Runs on both devices. The check by hand with the real AD keys is still open
(M10 in the [checklist](../../firmware/main/docs/ACCEPTANCE.md)). The high score is
lost when the device is switched off.

[All games](README.md)
