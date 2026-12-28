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
| Two 18650 cells in parallel (1S2P) and a power-bank module on the FM5324HJ1 | [Power supply](#power-supply) | Not tested yet. **Do not connect to the boards before the tests below** |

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

## Power supply

Two 18650 lithium-ion cells in parallel (**1S2P**) and a power-bank module built on
the **FM5324HJ1**, a chip that holds the charger, the 5 V converter and the charge
display of a power bank.

```text
USB charger, 5 V ──> power-bank module, FM5324HJ1 ──> 5 V ──> CrowPanel and ThinkNode
                               │
                     two 18650 cells, 1S2P, 2.9 to 4.2 V
```

Two cells in parallel keep the voltage of one cell and have twice its capacity.
The chip is made for a single cell, so 1S2P fits it. Two cells in series (2S1P)
would not.

### The FM5324HJ1

From the [datasheet](REFERENCES.md#power-supply), version 1.0 of 2023-11-30.
Nothing here has been measured on our module.

| Property | Value |
|---|---|
| Charging input | 4.7 to 5.5 V recommended, **6 V at most** |
| Charging current | up to 2.0 A from a 5 V input |
| End of charge | 4.20 V, when the current falls to about 300 mA |
| Deeply discharged cells | below 3.0 V charged with about 270 mA |
| Output | 5.1 V without load; up to 2.4 A at 5 V |
| Efficiency of the converter | up to 94 % |
| Protection | output over 3.0 A, short circuit, overheating |
| Empty battery | the output stops at 2.90 V; to start, the cells need 3.21 V |
| Small load | **below about 80 mA the output switches off after 24 to 40 seconds** |
| Its own consumption in standby | about 55 µA |
| Charge display | one to four LEDs |
| Button | short press: output on; press twice: off; long press: torch. Differs between versions |
| Air temperature | 0 to 50 °C |

The chip is also sold in versions with a smaller current, another full-charge
voltage or no switch-off at a small load. Which one our module has is to be
checked.

### What this means for Meshboy

- **Current.** The vendor ratings of the two boards add up to 3 A (2 A and 1 A),
  more than the 2.4 A of the chip. These are ratings, not what the boards really
  take; that has to be measured, with the radio sending and its battery charging.
- **Switch-off at a small load.** If the device ever takes less than about 80 mA,
  for example with a dark screen, the module will cut its power. Either the load
  stays higher, or the module has a version of the chip without this function.
- **Charging while playing.** When the charger is unplugged, the converter starts
  after a delay. The 5 V may be missing for a moment, and the CrowPanel could
  restart.
- **Three chargers.** The CrowPanel and the ThinkNode have battery chargers of
  their own. The 18650 cells belong to the power-bank module only: never connect
  them to J16 of the CrowPanel or to the battery connector of the ThinkNode.
- **Charge level.** It is shown by the LEDs of the module. The firmware cannot
  read it.

### Still open

| Question | Why it matters |
|---|---|
| Type, capacity and age of the cells | Running time. Cells in parallel must be of the same type and state |
| Is there a protection circuit, on the module or in the cells? | The datasheet does not say that the chip replaces it |
| Exact module and version of the chip | Current, switch-off at a small load, button |
| How the 5 V reaches the two boards | One USB cable for each, or a common 5 V line with a power switch |
| Where the button and the LEDs go in the enclosure | The user has to see the charge |

### Tests before connecting the boards

Use a dummy load, not the boards. Write the results down.

1. Before joining the cells: the voltage of each. Join them only when both are
   equal, within a few hundredths of a volt. Then check the polarity.
2. Charge under supervision, on a surface that does not burn: current, end
   voltage, temperature of the cells and of the module.
3. Output without load, at 0.5, 1, 2 and 2.4 A: voltage, ripple, temperature.
4. A load under 80 mA: does the output switch off, and after how long?
5. Plug the charger in and out under load: is there a gap in the 5 V?
6. Discharge until the module stops: the voltage at which it does.
7. The real current of the CrowPanel and of the ThinkNode, each from USB, with full
   brightness, sound and radio transmission.

## Safety

- **Never connect the two 3V3 outputs, the 5 V pins or the batteries of the
  boards to each other.** For now each board has its own USB supply.
- **Never switch on the radio without its antenna.** It can damage the
  transmitter.
- **Do not power the boards from the 18650 cells yet.** First the module has to
  pass the [tests with a dummy load](#tests-before-connecting-the-boards), and it
  must be clear how the cells are protected.
- **The cells go in parallel (1S2P), never in series.** The module is made for the
  voltage of one cell. Join only equal cells with equal voltage: otherwise a large
  current flows from one into the other.
- Do not short-circuit, pierce or solder the cells, and do not use damaged ones.
  Use a holder or spot-welded tabs.
- Do not leave one board powered through the UART wires while the other is off.
  This has to be studied before the boards get separate power switches.
- Use the LoRa region that matches the radio version and local rules.
- The device is for children. The final version needs a closed enclosure with no
  access to the battery, and a protected battery.
