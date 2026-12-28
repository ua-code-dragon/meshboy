# Hardware

The facts below come from vendor schematics, datasheets and wikis, linked in
[REFERENCES.md](REFERENCES.md). "To check" means nobody has confirmed it on our
own boards yet.

## Parts

| Part | Role | Notes |
|---|---|---|
| Elecrow CrowPanel Pico HMI 3.5" (DIS01135P) | Screen, controls, games, chat | Schematic V1.0, 2024-04-12 |
| Elecrow ThinkNode M2 (CIL13002M) | Meshtastic radio | Our board is marked `ThinkNode-M2 V1.1` |
| Five-button AD KEY module | Game buttons | One analog output. Keyestudio KS0466 is the reference, our exact model is to be confirmed |
| microSD card | Optional storage | FAT16, FAT32 or exFAT |
| Two 18650 cells and a charging board | Future power supply | Not identified yet. **Do not connect** |

## CrowPanel Pico HMI 3.5"

| Component | Type | Connection |
|---|---|---|
| Microcontroller | RP2040, two Cortex-M0+ cores up to 133 MHz, 264 KB RAM | |
| Flash | The vendor documents disagree on the type. One of our boards reports JEDEC ID `EF 40 17`, a Winbond 8 MB chip. The firmware uses only the first 2 MB | QSPI |
| Display | 3.5" TFT, 480×320, ILI9488 controller | SPI1, CS GP9, D/C GP8, reset GP15 |
| Touch | Resistive, XPT2046 controller, one touch point | SPI1, CS GP16, IRQ GP17 |
| microSD | SPI mode, no card-detect contact | SPI1, CS GP22 |
| Shared SPI1 bus | | SCK GP10, MOSI GP11, MISO GP12 |
| Backlight | Through a transistor, PWM dimming | GP18 |
| Buzzer | Magnetic, through a transistor, 2.7 kHz | GP14 |
| USB-UART | CH340X, USB-C port **J15** | UART0: GP0, GP1 |
| Native USB | USB-C port **J14**, firmware loading | RP2040 USB |
| Battery | 4054A charger, connector J16 (PH2.0) | Voltage on GP29, divided by 2 |
| 3.3 V supply | HM3416H step-down converter | Also the ADC reference |

Vendor input rating: 5 V / 2 A.

### Pins on the J2 header

One row of 16 contacts, 2.54 mm pitch, along the edge with USB-C J15.

| Contact | Pin | Function | Use in Meshboy |
|---|---|---|---|
| 1, 2 | GP0, GP1 | UART0 TX, RX | Diagnostic messages, shared with J15 |
| 3, 4 | GP2, GP3 | I2C1 SDA, SCL | Free |
| 5, 6 | GP4, GP5 | UART1 TX, RX | **Link to the ThinkNode** |
| 7, 8 | GP6, GP7 | I2C1 SDA, SCL | **Buttons A and B**, to GND |
| 9 | GP19 | GPIO | **Button MODE**, to GND |
| 10, 11 | GP20, GP21 | I2C0 SDA, SCL | Free, also on connector J6 |
| 12 | GP26 | ADC0 | **AD KEY module** |
| 13 | GP27 | ADC1 | Reserved for a second AD KEY module |
| 14 | GP28 | ADC2 | Reserve |
| 15 | GND | Ground | AD KEY and the buttons |
| 16 | 3V3 | 3.3 V | AD KEY power |

The seller's pin table has two mistakes: it marks GP5 as UART1 TX and swaps ADC0
with ADC1. The table above follows the schematic. The full list of all RP2040
pins with evidence is in
[PIN_OWNERSHIP.md](../firmware/crowpanel_diag/docs/PIN_OWNERSHIP.md).

## ThinkNode M2

| Component | Type |
|---|---|
| Module | ESP32-S3-WROOM-1-N4R8: 4 MB flash, 8 MB PSRAM, Wi-Fi and Bluetooth LE |
| Radio | Semtech SX1262 with TCXO, 868 MHz (EU) or 915 MHz (US) version. Which one we have is to be checked |
| Display | 1.3" OLED, 128×64, SH1106 controller |
| Helper microcontroller | STC8G1K08A |
| USB-UART | CH340K |
| Power | IP2301 charger, TPAP2112K-3.3 regulator, 1000 mAh battery in our device |

Vendor input rating: 5 V / 1 A.

| Function | ESP32-S3 pins |
|---|---|
| SX1262 CS / SCK / MOSI / MISO | 10 / 12 / 11 / 13 |
| SX1262 reset / busy / DIO1 | 21 / 14 / 3 |
| OLED SCL / SDA / power | 15 / 16 / 46 |
| Function button / power button | 47 / 4 |
| USB UART TX / RX | 43 / 44 |
| Buzzer | 5 |

### Expansion row

12 contacts. The numbers are ours: top to bottom, with the battery to the left
of the row.

| Contact | Label | Use in Meshboy |
|---|---|---|
| 1 | IO2 | Reserve |
| 2 | IO8 | **UART TX**, not used by the radio firmware |
| 3 | IO18 | **UART RX**, not used by the radio firmware |
| 4, 5 | IO19, IO20 | Not used: USB D−, D+ |
| 6 | IO38 | Reserve |
| 7, 8, 9 | IO39, IO40, IO41 | Not used: JTAG |
| 10 | 3V3 | **Do not connect** to the CrowPanel 3V3 |
| 11 | 5V | Not used: the vendor calls it VBUS, how it is wired is to be checked |
| 12 | GND | Common ground |

## AD KEY module

Five buttons share one analog output: each button gives a different voltage. The
firmware measures the voltages and learns which button is which, so nothing is
hard-coded.

| Module | CrowPanel J2 |
|---|---|
| VCC | 16 (3V3) |
| GND | 15 (GND) |
| OUT | 12 (GP26) |

- Power the module from 3.3 V only. With 5 V its output would damage the RP2040.
- Before connecting OUT, measure its voltage range with a multimeter.
- Only one button at a time is recognised. If several are pressed, the module
  reports one of them.

## Buttons A, B and MODE

Three push buttons, each between its J2 contact (7, 8, 9) and GND. The pull-ups
inside the RP2040 are used. Wiring and check:
[WIRING.md](../firmware/main/docs/WIRING.md#5-buttons). Planned, not fitted yet.

## Connecting the two boards

Works on our first pair, through connector UART1. Three wires, 3.3 V logic, step by step in
[WIRING.md](../firmware/main/docs/WIRING.md):

| Signal | CrowPanel UART1 connector (J1) | or CrowPanel J2 | ThinkNode |
|---|---|---|---|
| GND | 1st contact | contact 15 | contact 12: GND |
| 3.3 V | 2nd contact | contact 16 | **leave unconnected** |
| GP4, UART1 TX | 3rd contact | contact 5 | contact 3: IO18, RX |
| GP5, UART1 RX | 4th contact | contact 6 | contact 2: IO8, TX |

Use the connector or the J2 pins, not both. The contacts of J1 (HY2.0-4P) are
counted from the end nearest USB-C J14. This order comes from the vendor's board
file: check the cable with a multimeter before use.

## Safety

- **Never connect the two 3V3 outputs, the 5 V pins or the batteries of the
  boards to each other.** For now each board has its own USB supply.
- **Never switch on the radio without its antenna.** It can damage the
  transmitter.
- **Do not use the 18650 cells yet.** The type of the charging board, the way
  the cells are connected and their protection are unknown. Two cells in parallel
  (1S2P) and two in series (2S1P) need different chargers, protection and
  converters.
- Do not leave one board powered through the UART wires while the other is off.
  This has to be studied before the boards get separate power switches.
- Use the LoRa region that matches the radio version and local rules.
- The device is for children. The final version needs a closed enclosure with no
  access to the battery, and a protected battery.
