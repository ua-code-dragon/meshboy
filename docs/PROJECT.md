# The project

## Goal

Meshboy is a portable gaming and communication device for children. Its purpose
is to help them cope with stress during the war in Ukraine: something to play
with, alone or together, and a way to write to friends nearby when there is no
Internet or mobile coverage, for example in a shelter.

## Who makes it

Meshboy is developed by students of Kyiv KPI (National Technical University of
Ukraine "Igor Sikorsky Kyiv Polytechnic Institute") for participation in
[EPICS in IEEE](https://epics.ieee.org/about/), the IEEE programme in which
students design and build engineering solutions for their communities.

## Inspiration

The developers were inspired by the features of two devices:

- **The Pip-Boy from Fallout:** a personal terminal that is always with you,
  with a green phosphor screen that brings messages, status and tools together.
- **The Nintendo Game Boy:** a simple, sturdy handheld with real buttons, where
  you switch it on and play.

## What the device should do

| Feature | Description |
|---|---|
| Chat | Text messages in Ukrainian and Latin script, typed on the touchscreen, with clear delivery status and a limited history |
| Mesh radio | Messages travel over LoRa through [Meshtastic](https://meshtastic.org/) nodes. No Internet, phone, Wi-Fi or fixed infrastructure is needed, and other nodes can pass messages on |
| Games on one device | Arcade games played with physical buttons |
| Games together | Turn-based games over the radio. Checkers and Dots are made; Go (9×9 first) and Battleship are candidates |
| Shared challenges | Brick breaker where both players get the same level and compare scores. The game for one player is made, its levels already depend only on a number that two devices could share; comparing scores is planned. Fast real-time games do not suit LoRa |
| Storage | Optional microSD card for the chat archive and saved data |

The games that are ready: [Games](games/README.md). What comes next:
[Future improvements](#future-improvements).

## Principles

1. **Works without a network.** Two devices in radio range are enough.
2. **Chat keeps running during a game.** Changing screens must not drop the
   connection.
3. **Facts before code.** Pins, controllers and voltages are taken from
   schematics and measurements. They are never guessed.
4. **Honest test results.** A physical test counts as passed only after it was
   done on real hardware. Compiling or simulating is not enough.

## Stages and status

| # | Stage | Status |
|---|---|---|
| 1 | Inventory, configuration backup, connector and schematic review | Schematic review of the CrowPanel is done, see the [pin matrix](../firmware/crowpanel_diag/docs/PIN_OWNERSHIP.md) |
| 2 | Radio on its own: USB, display, buttons, battery, chat between two nodes | Planned, no results recorded here |
| 3 | Display board on its own: [diagnostic firmware](../firmware/crowpanel_diag/README.md) | **Firmware is ready and tested on a computer. Bench tests are still to be done**, see the [acceptance matrix](../firmware/crowpanel_diag/docs/ACCEPTANCE_MATRIX.md) |
| 4 | UART stress test of the display board: 10 000 blocks with checksums, zero errors | Passed inside the chip on one board, 2026-12-20. With a wire between the pins: to be done |
| 5 | Meshtastic serial protocol (PROTO) through a separate USB-UART adapter | Client checked against the official protobufs, then with a real radio directly over the three wires |
| 6 | Both boards joined by a three-wire cable: settings sync, chat, reconnection | [Main firmware](../firmware/main/README.md) works on two pairs: settings, chat, reconnection. Open points are in the [checklist](../firmware/main/docs/ACCEPTANCE.md) |
| 7 | Game protocol: first simulated with lost, repeated and reordered messages, then over the radio | Done with checkers: simulated, then a whole game between two devices over the radio. Dots: simulated, then a whole game between two devices with `autoplay` |
| 8 | Battery and power supply, tested with dummy loads before any board is connected | Parts chosen: two 18650 cells, 1S2P, and a power-bank module on the FM5324HJ1. [The tests](HARDWARE.md#tests-before-connecting-the-boards) are still to be done |
| 9 | Enclosure, antenna position, running time, long mixed-load test | Planned |

There is no finished Meshboy device yet. The repository holds the stage 3
diagnostic firmware (called **T01** in its documents) and the main firmware for
stages 4 to 7 (**T02**; the game Dots is **T03**, the brick breaker **T04**).

## Future improvements

Plans, not promises. None of this is built yet, and the open points have to be
settled first.

### GPS receiver

**What for**

- **Clock.** The device does not keep the time without power: today it is set by
  hand or taken from the radio. Satellites give the exact time and date without
  any network.
- **Position sharing.** Friends could see where the other one is, or how far and
  in which direction, over the same radio.

**What is known**

- Meshtastic can use a GPS module connected to free pins of the radio board, and
  it can also take a position from the device connected to it. It sends positions
  by itself, by default every 15 minutes and more often when the node moves
  ([position settings](https://meshtastic.org/docs/configuration/radio/position/)).
- How exact the shared position is can be set for each channel, down to "never
  send" ([channel settings](https://meshtastic.org/docs/configuration/radio/channels/)).

**To be settled**

- Which board gets the receiver. Both UARTs of the CrowPanel are in use, for the
  radio and for messages on J15; free are GP2, GP3, GP20 and GP21 (I2C). The
  ThinkNode has the reserve contacts IO2 and IO38.
- Time inside a building. A shelter has no view of the sky, so the receiver
  needs a small backup battery that keeps its clock running.
- **Privacy.** The device is for children. Sharing the position has to be off
  until it is switched on, go only to chosen people, and be easy to see and to
  stop.
- Power and the place of the antenna in the enclosure.

### Voice messages

**What for.** Speaking is easier than typing, above all for small children.

**What is known**

- The radio setting we use, LONG_FAST, carries at most 1.07 kbit a second, and in
  the EU 868 MHz band a device may send only 10 % of the time
  ([radio settings](https://meshtastic.org/docs/overview/radio-settings/)). Live
  speech does not fit. Short recorded messages, sent in parts and played when all
  of them have arrived, can.
- Meshtastic has a voice module with the Codec2 codec, but only for 2.4 GHz radios
  ([audio module](https://meshtastic.org/docs/configuration/module/audio/)). Our
  radio works at 868 MHz, so we need our own way.
- For scale: ten seconds of speech at 700 bits a second, the lowest rate in that
  module, are 875 bytes. That is five messages of the present size (200 bytes) and
  at least 6.5 seconds of sending. Every bit saved by a better codec counts.

**What we plan**

1. A microphone on the CrowPanel. GP28 (ADC2) is free for an analog one. The buzzer
   cannot play speech, so a small speaker with an amplifier is needed too.
2. Our own codec with very high compression, compared with Codec2 by listening
   tests, in Ukrainian too.
3. A format for voice messages: parts, a check of each, a repeat of the lost ones
   only, and a limit on the length that leaves room for text and games.

**To be settled**

- Memory: 247 of the 264 KB of RAM are in use, so the codec and the recording need
  room to be made.
- Whether the RP2040 is fast enough for the codec while the screen and the radio
  keep working.

### More games

- **Go**, 9×9 first, and **Battleship** for two, over the same protocol as checkers.
- **A brick breaker challenge:** both players get the same stages and compare their
  scores. The stages already depend only on a number that two devices could share.
