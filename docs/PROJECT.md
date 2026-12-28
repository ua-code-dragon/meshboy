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
| 8 | Battery and power supply, tested with dummy loads before any board is connected | Planned |
| 9 | Enclosure, antenna position, running time, long mixed-load test | Planned |

There is no finished Meshboy device yet. The repository holds the stage 3
diagnostic firmware (called **T01** in its documents) and the main firmware for
stages 4 to 7 (**T02**; the game Dots is **T03**, the brick breaker **T04**).
