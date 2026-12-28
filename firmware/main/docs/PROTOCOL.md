# Meshboy protocol, version 1

Chat and games use the same message format. A message is the content of one
Meshtastic packet on port `PRIVATE_APP` (256). Code: `src/core/mbproto.h`,
`comm.c` (delivery), `gpair.c` (games).

## Message

Numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `'M' 'B'` |
| 2 | 1 | version, 1 |
| 3 | 1 | type |
| 4 | 1 | flags: 1 = the time is Unix time, 2 = please confirm, 4 = sent again |
| 5 | 2 | message id: grows by one per message, random start after power-on |
| 7 | 4 | time of sending: Unix time, or seconds since power-on if no clock is set |
| 11 | 1 + n | sender: length and nickname, UTF-8, 1–20 bytes |
| | 1 + n | recipient: length and nickname; length 0 = everyone |
| | rest | body, depends on the type |

The whole message is at most 200 bytes, a chat text 140 bytes (70 Ukrainian or
140 Latin letters). The limit comes from the radio's serial port: its receive
buffer holds 256 bytes.

Nicknames may repeat. Devices are told apart by the Meshtastic node number of the
packet; equal names are shown as `Name#2ea0`.

## Types

| Type | Name | Body | Confirmed |
|---|---|---|---|
| 0x01 | TEXT | UTF-8 text | if addressed |
| 0x02 | ACK | id u16, result u8 | no |
| 0x03 | HELLO | games u8 (bit 0 = checkers, bit 1 = dots), 1 = please answer | no |
| 0x10 | GAME_INVITE | session u16, game u8, rules version u8 | if addressed |
| 0x11 | GAME_ACCEPT | session u16 | yes |
| 0x12 | GAME_REJECT | session u16, reason u8 | yes |
| 0x13 | GAME_START | session u16, game u8, colour of the accepter u8 (0 white or red, 1 black or blue) | yes |
| 0x14 | GAME_MOVE | session u16, move number u16 (from 1), game data | yes |
| 0x15 | GAME_CLOSE | session u16, reason u8 | yes |
| 0x16 | GAME_STATE_REQ | session u16 | yes |
| 0x17 | GAME_STATE | session u16, game u8, colour of the receiver u8, move number u16, flags u8 (1 = the receiver was the host), game data | yes |

Results in ACK: 0 done, 1 refused, 2 not supported, 3 no such session.

Reasons: 1 declined, 2 busy, 3 seat taken, 4 not supported, 5 withdrawn, 6 gave
up, 7 finished, 8 draw, 9 no answer, 10 boards differ, 11 session lost.

## Delivery

1. An addressed message goes to the recipient's node with Meshtastic's
   `want_ack`. The radios repeat it themselves.
2. The recipient's Meshboy answers with ACK.
3. No ACK in 35 seconds, or 15 seconds after the recipient's radio has confirmed
   the packet: the message is sent again with the same id, three times in all. The receiver recognises repeats by node, id and type, does not show
   them twice and confirms again with the same result.
4. If the radio says that the recipient's key is unknown, the message is sent on
   the channel. Its recipient field is then the node number, `!8fcf2ea0`.
5. A message to everyone is not confirmed. "On the air" means that another radio
   was heard repeating it.

ACK is sent with `want_ack` too, so the radio repeats it until it has arrived.

After receiving a packet Meshboy stays silent for 1.2 seconds (2.5 with slow
presets). The radio sends its own receipt in this time, and a packet right behind
the receipt is often damaged at the other end: on our two ThinkNodes 4 of 6 such
packets, and none of 13 others.

At least 1.5 seconds pass between packets. When the radio reports the airtime
limit, messages wait.

Ordinary Meshtastic texts are shown in the chat too, marked `(Meshtastic)`. The
participants are the nodes that have written since power-on; HELLO is sent once
after connecting and with *WHO IS HERE?*.

## Paired game

```text
 host                               guest
 INVITE (addressed or everyone) ->
                                <-  ACCEPT      the ACK confirms the seat;
                                                a later guest gets "refused"
                                <-  START       the guest chooses the colour
                                <-  MOVE 1      and goes first
 MOVE 2                         ->              ... until the end
                      CLOSE  <->                to leave early
```

- The sender of INVITE is the host. Session = host's node + session number.
- The guest moves first with either colour. The rules are symmetrical.
- One game message is in flight at a time.
- An invitation lives 3 minutes. An unanswered move is repeated after 1, 2, 4, 8
  and 16 minutes, then the player is asked to press SYNC.

**After a restart** one device has lost the game and answers "no such session".
The other then sends GAME_STATE and the game goes on. A game that was left on
purpose does not come back.

**If the boards differ**, the receiver of a move refuses it and asks for
GAME_STATE. After three failures the game is closed.

## Checkers 100 (game 1, rules version 1)

Squares are numbered 0–49, one less than in the official rules.

- **Move data:** from u8, to u8, number of captured pieces u8, their squares, u32
  hash of the position after the move. The receiver looks the move up in its own
  list of legal moves, so an impossible move is never played.
- **State data:** 19 bytes of position (50 × 3 bits: 0 empty, 1 white man, 2 black
  man, 3 white king, 4 black king; bit 150 = black to move), counters for the draw
  rules (3 bytes), result, last move from and to.
- **Hash:** FNV-1a over the 50 squares and the side to move.

## Dots (game 2, rules version 1)

A 12 × 12 grid; point = y × 12 + x, 0–143, from the top left. Red is colour 0,
blue 1. The game starts with red at (5,5) and (6,6), blue at (6,5) and (5,6).
Rules: `src/core/dots.h`.

- **Move data:** point u8 (255 = pass), u32 hash of the position after the move.
  The receiver plays the move on its own board and compares the hash, so a
  move that is not legal there, or boards that differ, are refused.
- **State data:** 56 bytes. 144 points × 3 bits (0 empty, 1 red dot, 2 blue
  dot, 3 empty in a red area, 4 empty in a blue area, 5 captured red dot, 6
  captured blue dot), then side to move | passes in a row << 1, then the last
  move (point, 255 pass, 254 none). Scores and free points are counted from the
  points.
- **Hash:** FNV-1a over the 144 points, the side to move and the passes.

## Adding a game

1. Rules and a `gp_rules_t` table (begin, peer move, over, save, load), see
   `ckpair.c` or `dtpair.c`. Take the next game number in `mbproto.h`.
2. Add the table to `s_rules` in `ui/mb.c`, a page, and a line in `k_games` in
   `ui/page_games.c` (it also says which page opens the paired game). The side
   panel of a board game, `ui/gpanel.c`, already handles invitations, colour,
   SYNC, giving up and playing again. Four games fill the games page; a fifth
   needs a second page.
