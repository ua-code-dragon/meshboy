# Architecture

Meshboy joins two ready-made boards. One runs the screen, controls, chat and
games. The other is the radio.

```text
 touchscreen ─┐
 buttons ─────┼─► CrowPanel Pico 3.5"  ◄── UART, 3.3 V ──►  ThinkNode M2  ──► LoRa mesh
 microSD ─────┘   RP2040                   Meshtastic       ESP32-S3 + SX1262
                  Meshboy firmware         protobuf API     stock Meshtastic firmware
```

| Part | Responsible for |
|---|---|
| CrowPanel, RP2040 | Screens, touch keyboard, buttons, chat, game rules, saved data, Meshtastic client |
| ThinkNode M2, ESP32-S3 | Radio, routing, message delivery, list of nodes, its own small display and battery |

The ThinkNode keeps its standard Meshtastic firmware, so it stays compatible
with other Meshtastic devices and can be updated separately.

> **State:** the [main firmware](../firmware/main/README.md) has the radio link,
> chat and paired games. They work between two devices with real ThinkNodes. The
> [bench checklist](../firmware/main/docs/ACCEPTANCE.md) lists what is still open.

## Firmware on the CrowPanel

There are two firmwares, both in C on the Raspberry Pi Pico SDK. The
*diagnostic* firmware tests the display board. The *main* firmware uses its
drivers, graphics and test pages without changes and adds the radio, chat and
games; its own parts are listed in its
[README](../firmware/main/README.md#code). Layers of the shared code, from the
bottom up:

| Folder in `firmware/crowpanel_diag/` | Contents |
|---|---|
| `src/board.h`, `src/config.h` | Pin map with evidence, adjustable settings |
| `src/hal/` | Drivers: shared SPI bus, ILI9488 display, XPT2046 touch, SD card, ADC sampling, flash storage, buzzer and backlight |
| `src/gfx/` | Text, shapes, images and a font with Ukrainian letters |
| `src/core/` | Logic without hardware access: button recognition, touch calibration, UTF-8 editing, SD checks, the game. Tested on a computer |
| `src/ui/` | Screens, touch events, main loop |
| `src/lang/` | Screen texts, one file per language (`en.h`, `uk.h`); the language is chosen when building. The main firmware adds `mb_en.h` and `mb_uk.h` |
| `third_party/fatfs/` | FatFs configuration. The library itself is downloaded by `make deps` |

Design rules:

- **Screen text only from `src/lang/`.** Every text the display shows is a
  `TXT_...` literal from the language table: a language that lacks a text
  does not build, and the compiler checks every printf format. The USB console and the reports
  stay English.
- **No full-screen buffer.** One 480×320 16-bit frame needs 307 200 bytes, more
  than the RP2040's 264 KB of RAM. Screens are drawn in parts.
- **Nothing blocks the main loop.** SD files are processed in 4 KiB pieces, and
  the firmware never waits for a USB host.
- **The display, touch controller and SD card share one SPI bus**, so every
  transfer goes through a single bus driver.
- **Flash is written only when the user confirms**, for example when saving a
  calibration.
- **Long calculations run on the second core**, so the screen, the radio and the
  buttons never wait for them.

## Radio link

- UART1 of the CrowPanel, 115200 baud, 8N1, three wires. Wiring and the one-time
  setup of the radio: [WIRING.md](../firmware/main/docs/WIRING.md).
- The ThinkNode's Meshtastic Serial Module runs in `PROTO` mode. The boards
  exchange `ToRadio` and `FromRadio` protobuf messages, not plain text.
- Each message has a 4-byte header: `0x94 0xC3`, then the length in two bytes,
  most significant first. A length over 512 means a damaged frame, and the
  receiver goes back to looking for the header
  ([Meshtastic client API](https://meshtastic.org/docs/development/device/client-api/)).
- The client is our own small C code (`firmware/main/src/core/mtclient.c`),
  written against Meshtastic 2.6.5, commit `0d800b7`, the version on our radios,
  and checked against the official Python protobufs.
- The radio's receive buffer is 256 bytes, so frames are kept shorter and each one
  waits for the radio's answer to the previous one.
- The CrowPanel configures the radio over the same UART with admin messages, and
  reads the settings back.
- Debug text never goes over this UART. USB is used for diagnostics.
- The output to the radio is switched off until the radio is seen to be powered.

All devices of a group need the same LoRa region, modem preset, and channel name
and key. Use the `CLIENT` role at first. Channel keys are secrets: never commit
them or the output of `meshtastic --info`.

## Message and game protocol

Chat and games share one format on Meshtastic's `PRIVATE_APP` port (256):
message id, time, sender, recipient, type and content, with a magic number and a
version in front. The full description is in
[PROTOCOL.md](../firmware/main/docs/PROTOCOL.md).

- Repeated messages are harmless, and old or out-of-order moves are rejected.
- A confirmation by the other Meshboy is different from the mesh's own delivery
  confirmation.
- Retries and message rate are limited, because LoRa is slow and shared.
- Every move carries a checksum of the board. After a restart or a difference the
  whole position is sent.
- Planned: in Battleship, state messages and logs must not reveal the ships.
- A node in the node list is not necessarily online now.
