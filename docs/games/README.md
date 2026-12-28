# Games

Four games are made. All of them are in the mode **GAMES** of the
[main firmware](../../firmware/main/README.md), in English or in Ukrainian.

| Game | Players | Controls | In short |
|---|---|---|---|
| [**SIGNAL RUN**](signal-run.md), «Сигнал» | 1 | AD KEY module or buttons | Fly a courier drone through caves to the relay mast |
| [**BRICK BREAKER**](brick-breaker.md), «Блоки» | 1 | touch or keys | Break all the bricks with the ball; every stage is random |
| [**CHECKERS 100**](checkers-100.md), «Шашки» | 1 or 2 | touch or keys | International draughts on 100 cells, with the program or with a friend |
| [**DOTS**](dots.md), «Точки» | 1 or 2 | touch or keys | Surround the dots of the other colour, with the program or with a friend |

| English | Українська |
|---|---|
| ![List of games, English](../../firmware/main/docs/sim-screens/en/games.png) | ![List of games, Ukrainian](../../firmware/main/docs/sim-screens/uk/games.png) |

*All pictures and animations here come from the computer simulator, which runs
the code of the main firmware. The names and messages in them are examples.*

## Playing with a friend

Checkers and Dots can be played by two devices over the radio, with no Internet
and no phone.

| English | Українська |
|---|---|
| ![Checkers with a friend, English](../../firmware/main/docs/sim-screens/en/friend.gif) | ![Checkers with a friend, Ukrainian](../../firmware/main/docs/sim-screens/uk/friend.gif) |

*Waiting for the radio is shown about ten times faster than it is.*

1. Press **WITH A FRIEND** and choose a person, or invite everyone.
2. The invitation appears in the friend's list of games. It is valid for 3
   minutes.
3. The one who accepts chooses the colour and goes first.
4. Each move is sent as a short message and repeated until the other device
   confirms it.

- The chat works during a game. A new message is shown at the top of the board.
- Leaving the page does not end the game: GAMES returns to it.
- **SYNC** asks the other device for the position again, if a move seems lost or
  a device was restarted. **GIVE UP** ends the game.
- One game with a friend at a time.

| | English | Українська |
|---|---|---|
| An invitation | ![Invitation, English](../../firmware/main/docs/sim-screens/en/invitation.png) | ![Invitation, Ukrainian](../../firmware/main/docs/sim-screens/uk/invitation.png) |
| Choosing the colour | ![Choosing the colour, English](../../firmware/main/docs/sim-screens/en/choose_colour.png) | ![Choosing the colour, Ukrainian](../../firmware/main/docs/sim-screens/uk/choose_colour.png) |
| A message during the game | ![Message, English](../../firmware/main/docs/sim-screens/en/notice.png) | ![Message, Ukrainian](../../firmware/main/docs/sim-screens/uk/notice.png) |

How the messages look on the air: [PROTOCOL.md](../../firmware/main/docs/PROTOCOL.md).

## Keys

The five keys of the AD KEY module and the buttons A and B can be given any
function in **KEY SETUP**. The standard setting is in the
[firmware README](../../firmware/main/README.md#keys-in-the-games).

| English | Українська |
|---|---|
| ![Key setup, English](../../firmware/main/docs/sim-screens/en/keys.png) | ![Key setup, Ukrainian](../../firmware/main/docs/sim-screens/uk/keys.png) |

The buttons A, B and MODE are planned but not fitted yet. Every game can be
played without them.

## What has been tested

A test on the computer is not a test on the device, so both are listed.

| Game | On the computer | On the devices |
|---|---|---|
| SIGNAL RUN | Unit tests, screens in both languages | Runs on both; the check by hand with the AD keys is open |
| Brick breaker | 9000 random stages, 800 played to the end | Runs on both, ball speed approved; the full check by hand is open |
| Checkers 100 | Move counts match the published tables; whole games with lost and repeated packets | A whole game between two devices over the radio, played by the devices themselves: 84 moves in 10 minutes |
| Dots | 2000 random games; whole games with lost and repeated packets | A whole game between two devices over the radio, played by the devices themselves: 140 moves in 34 minutes, no failed message |

Every test with its result: [bench checklist](../../firmware/main/docs/ACCEPTANCE.md).

## Planned games

Go (9×9 first) and Battleship for two, and a brick breaker challenge in which two
players get the same stages and compare their scores. See
[Future improvements](../PROJECT.md#future-improvements).
