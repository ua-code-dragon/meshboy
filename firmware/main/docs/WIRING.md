# Connecting the ThinkNode M2 and the buttons

The radio: three wires and one command over USB. After that the CrowPanel sets it
up by itself. The three buttons A, B and MODE are in [part 5](#5-buttons).

## 1. Wires

Switch both boards off: unplug USB from both, and switch the ThinkNode off with
its own button (it has a battery). Screw the antenna on.

On the CrowPanel use **either** the UART1 connector **or** the J2 pins. They are
the same two signals, so never both at once.

| Signal | UART1 connector (J1) | or J2 pin | | ThinkNode M2, expansion row |
|---|---|---|---|---|
| GND | 1st contact | contact 15, printed `GND` | — | **contact 12, `GND`** |
| 3.3 V | 2nd contact | contact 16 | ✗ | **leave unconnected** |
| GP4, UART1 TX | 3rd contact | contact 5, printed `4` | → | **contact 3, `IO18`** (radio receives) |
| GP5, UART1 RX | 4th contact | contact 6, printed `5` | ← | **contact 2, `IO8`** (radio sends) |

The wires cross: output goes to input. The ThinkNode contacts are counted from top
to bottom with the battery on the left of the row.

### UART1 connector

HY2.0, 4 contacts. They are counted here from the end nearest the short edge with
USB-C J14 towards the I2C connector:

```text
 edge with J14, BAT  |  GND   3.3V   GP4   GP5  |  I2C connector
                        1st   2nd    3rd   4th
                         |     |      |     |
            ThinkNode   12     X     IO18  IO8
```

(The schematic numbers the contacts the other way round: 1 = GP5, 4 = GND.)

- **Cut off or insulate the 3.3 V wire** of a ready-made cable.
- **Check the wires, do not trust their colours.** Power off, cable in the CrowPanel
  only: a multimeter must show a connection from the wires to the J2 pins printed
  `GND`, `4` and `5`. The order above is read from the vendor's V1.0 board file
  and has not been measured; our first pair works with it.
- The **I2C connector next to it is the same type**. The cable fits there too, but
  the radio does not work on it.

### J2 pins

```text
 CrowPanel J2                        ThinkNode M2 row
 contact 6   "5"    GP5 RX  <-------  2  IO8
 contact 5   "4"    GP4 TX  ------->  3  IO18
 contact 15  "GND"  GND     --------  12 GND
```

**Do not connect** the 3V3 contacts (10 on the ThinkNode), the 5V contact (11) or
the batteries of the two boards to each other. Each board keeps its own supply.

Recommended: a 1 kΩ resistor in each of the two signal wires. It limits the
current if one board is on while the other is off, and does not disturb 115200
baud.

Where the pins come from: CrowPanel schematic V1.0
([PIN_OWNERSHIP](../../crowpanel_diag/docs/PIN_OWNERSHIP.md)) and board file; for
the ThinkNode, `variants/ELECROW-ThinkNode-M2/variant.h` of the firmware that is on our radios
(2.6.5, commit `0d800b7`): IO8 and IO18 are used by nothing else.

## 2. Switch on the radio's UART, once

From the factory the ThinkNode does not listen on any expansion pin, so this one
step needs its USB port. Switch the radio on with its PWR button and find the port
with `ls /dev/cu.*`: it is called `wchusbserial…`, and the number differs. No such
port: take a cable that carries data, or connect through a USB hub or adapter. Then
in the repository root:

```bash
make radio-backup PORT=/dev/cu.wchusbserial120
```

```bash
make radio-setup PORT=/dev/cu.wchusbserial120
```

The second command is the same as:

```sh
meshtastic --port <PORT> --set serial.enabled true --set serial.mode PROTO \
  --set serial.rxd 18 --set serial.txd 8 --set serial.baud BAUD_115200 \
  --set serial.override_console_serial_port false
```

`backup/` contains the channel key. Git ignores it; do not share it.

## 3. Check

Switch both on. *CONFIG → 11 RADIO LINK* goes through `CONNECTING` and
`READING SETTINGS` to `READY`, within about 5 seconds.

| What the page shows | Meaning |
|---|---|
| Line GP5: silent | The radio is off, the two signal wires are swapped, the wire from IO8 is missing, or step 2 was not done. GP4 stays switched off until the radio answers, so an unpowered radio gets no current from it |
| the radio is driving it, but CONNECTING for ever | The wire from GP4 to IO18 is missing, or the mode is not `PROTO`, or the speed is not 115200 |
| Damaged or line errors growing | Bad contact, or no common GND |
| `! POWER SAVING IS ON` | Switch `power.is_power_saving` off, otherwise the radio sleeps and misses bytes |
| `! MANAGED` | The radio refuses settings from the UART (`security.is_managed`) |

To test the CrowPanel side alone, take the ThinkNode wires off, connect GP4 to
GP5 and press *LOOPBACK TEST*: 10 000 numbered blocks with checksums, about a
minute. The USB command `uarttest` does the same inside the chip, without a wire.

## 4. Settings over the UART

*CONFIG → 10 COMMUNICATOR*: choose the nickname and tap **SAVE + WRITE TO
RADIO**. This replaces the commands used on the bench:

| Command | In Meshboy |
|---|---|
| `--set lora.region EU_868` | REGION |
| `--set lora.modem_preset LONG_FAST` | SPEED |
| `--set device.role CLIENT` | always CLIENT |
| `--set lora.channel_num 0` | always 0: the frequency follows from the channel name |
| `--ch-set name "Meshboy"` | CHANNEL |
| `--ch-set psk 0x…` | KEY: the **standard Meshboy key** is built in, so nothing has to be entered. Your own key is made from a phrase (SHA-256); an empty phrase brings the standard key back. USB command `psk <64 hex>` sets a given key |
| owner name | the nickname is also written as the radio's name |

Only what differs is written. The radio restarts, Meshboy reads everything back
and says whether it matches. Other settings of the radio are kept.

How it works: Meshboy sends the radio Meshtastic *admin messages* addressed to
itself. The radio accepts them from its own serial port without a password.

## 5. Buttons

Three push buttons (normally open). Each connects its J2 contact to GND when
pressed. Power off while soldering.

| Button | CrowPanel J2 | Other side | Function |
|---|---|---|---|
| A | contact 7, printed `6` (GP6) | GND | FIRE, OK* |
| B | contact 8, printed `7` (GP7) | GND | BOMB, back* |
| MODE | contact 9, printed `19` (GP19) | GND | CONFIG → CHAT → GAMES |

\* In the games: can be changed in *GAMES → KEY SETUP*.

```text
 J2 contact 7   "6"   ---[1k]---  A     ---+
 J2 contact 8   "7"   ---[1k]---  B     ---+---  GND
 J2 contact 9   "19"  ---[1k]---  MODE  ---+
```

- **To GND, never to 3.3 V.** The pull-up resistors inside the RP2040 are used, so
  nothing else is needed, and no 3.3 V wire goes to the buttons.
- **1 kΩ** in each signal wire is recommended. It protects the pin if it is ever
  switched to output by mistake. The buttons work without it.
- **No capacitors.** The firmware ignores contact bounce (25 ms).
- **GND**: J2 has one GND contact, 15, which the AD KEY module uses too: join the
  wires there. Or take it from the free I2C connector (J6): in the vendor's board
  file its GND is the contact nearest USB-C J14, with 3.3 V right next to it. This
  has not been measured: check with a multimeter before connecting.

Check: *CONFIG → 6 BUTTONS* shows each button and counts its presses. If a button is
on a wrong contact, the page names the pin that went to GND instead. Then tap *ALL
THREE WORK*. Over USB, `pins` prints the same.

## Things to know

- **One client at a time.** The radio gives every message to the first program
  that asks. Close the `meshtastic` command line and the phone app while Meshboy
  is running. Bluetooth of the radio is off while Meshboy is connected.
- **The key.** The standard key is the same in every Meshboy and can be found in
  the source code: it joins devices, it does not hide the chat. For a private chat
  set the same phrase in every device. Equal *check codes* mean equal keys; the
  standard key has `5DF6E0E2`.
- **The region** must be the same in all devices, match the radio version, and
  be allowed where you are. `UA_868` (868.0–868.6 MHz, 1 % airtime, 14 dBm) is
  Meshtastic's own setting for Ukraine, `EU_868` is another band with 10 %.
