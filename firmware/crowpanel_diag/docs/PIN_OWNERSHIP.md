# CrowPanel Pico HMI 3.5" (DIS01135P) — pin-ownership matrix

Inspected 2026-11-24/25. Every row cites where the fact comes from. Nothing
here is inferred from cable colours, enclosure labels or connector families.

## Sources actually inspected

| Tag | Source | Revision / checksum |
|---|---|---|
| SCH | `CrowPanel-Pico-Display-3.5-inch-480320/Eagle_SCH&PCB/CrowPanel Pico Display-3.5_V1.0-240412.sch` (Eagle 9.6.2 XML; netlist extracted programmatically) | repo commit `d6c529b6b0ca12a16d2b7ee520c59cf6d689e1c8` (2025-06-06); file SHA-256 `fc3d413b…d7a` |
| BRD | `…/CrowPanel Pico Display-3.5_V1.0-240412.brd` (Eagle board XML; pad positions and top/bottom silkscreen text extracted programmatically, 2026-11-25) | same commit; file SHA-256 `e75c5249…ff83` |
| SCH-PDF | `…/CrowPanel Pico Display-3.5_V1.0-SCH.pdf` (text layer read with macOS PDFKit); identical (MD5 `c25a7d99…`) to the copy in CrowPanel-Pico-Display-Course-File | same commit; Course-File commit `1b897c488b7fda3d095e919e9d56c3167d11ccf8` |
| VEN | Vendor TFT_eSPI 2.5.43 `User_Setup.h`, `TFT_Drivers/ILI9488_Init.h`, `ILI9488_Rotation.h`, `Extensions/Touch.cpp` in `example/Arduino/LibrariesPico3.5/` | same commit |
| FW | Vendor factory firmware source `factory_sourcecode/PICO_3.5/PICO_3.5.ino` | same commit; factory UF2 SHA-256 `0e37d8c4c1e310b3145f4ffcb0d2e32736713969dcc546c724cd279d586494df` |
| LCD | `Datasheet/LCD_352326_Specification.pdf`: "Driver IC: ILI9488", "320xRGBx480", "Interface MCU8/16 SPI", backlight 110–130 mA | same commit |
| XPT | `Datasheet/XPT2046.pdf` + schematic part U3 "XPT2046" | same commit |

The schematic is **V1.0 (2024-04-12)**. The physical PCB revision of the
unit under test has not been inspected here — record it in the acceptance
matrix before relying on this table.

## RP2040 GPIO ownership

| GPIO | Schematic net | Connected to | Owner in MESHBOY-DIAG | Evidence |
|---|---|---|---|---|
| GP0 | GP0/UART0_TX | J2.1 header; R70 0R → CH340X RXD (USB-C **J15**) | stdio UART TX 115200 (diagnostics) | SCH |
| GP1 | GP1/UART0_RX | J2.2 header; R83 0R ← CH340X TXD | stdio UART RX | SCH |
| GP2 | GP2/I2C1_SDA | J2.3 only | **untouched** (optional digital key candidate) | SCH |
| GP3 | GP3/I2C1_SCL | J2.4 only | **untouched** (candidate) | SCH |
| GP4 | GP4/UART1_TX | J1.2 (HY2.0-4P), J2.5 | **untouched** — reserved for ThinkNode link | SCH |
| GP5 | GP5/UART1_RX | J1.1, J2.6 | **untouched** — reserved | SCH |
| GP6 | GP6*I2C1_SDA | J2.7 only | **untouched** (main firmware: button A) | SCH |
| GP7 | GP7*I2C1_SCL | J2.8 only | **untouched** (main firmware: button B) | SCH |
| GP8 | GP8/LCD_DC | LCD RS (D/C) | LCD D/C output | SCH, VEN `TFT_DC 8` |
| GP9 | GP9/LCD_CS | LCD CS | LCD chip select (high at boot) | SCH, VEN `TFT_CS 9` |
| GP10 | SPI_CLK | LCD WR(SCL), XPT2046 DCLK, SD SCLK; R25 1K pull-up | SPI1 SCK (shared) | SCH, VEN |
| GP11 | SPI_MOSI | LCD SDA, XPT2046 DIN, SD DI; R24 1K pull-up | SPI1 TX (shared) | SCH, VEN |
| GP12 | SPI_MISO | XPT2046 DOUT, SD DO; R40 10K pull-up. **LCD SDO not connected** | SPI1 RX (shared) | SCH |
| GP13 | GP13/LCD_BL | **no connection** in V1.0 | untouched | SCH |
| GP14 | GP14/BUZZER | Q2 (HXY2102) gate, R14 10K/NC; Q2 drain → B1 (BEEP_5025) –, B1 + → R4 3R → 3V3, D1 flyback | PWM 2.7 kHz 50 %, ≤ 2 s, low otherwise | SCH, FW `tone(14, 2700)` |
| GP15 | GP15/LCD_RST | LCD RESET | LCD reset | SCH, VEN `TFT_RST 15` |
| GP16 | GP16/TP_CS | XPT2046 CS | touch chip select | SCH, VEN `TOUCH_CS 16` |
| GP17 | GP17/TP_IRQ | XPT2046 PENIRQ, R105 10K pull-up | input (PENIRQ level shown on raw page) | SCH |
| GP18 | GP18/LCD_BL_PWM | Q1 gate (R8 10K/NC); Q1 drain → R9 0R → LCD LED-K; LED-A ← R27 3R ← 3V3 | backlight PWM 25 kHz (100 % = constant high, as vendor) | SCH, FW `digitalWrite(18, HIGH)` |
| GP19 | GP19* | J2.9 only | **untouched** (main firmware: button MODE) | SCH |
| GP20 | GP20/I2C0_SDA | J6.2 (HY2.0-4P), J2.10, R3 4.7K pull-up | untouched | SCH |
| GP21 | GP21/I2C0_SCL | J6.1, J2.11, R26 4.7K pull-up | untouched | SCH |
| GP22 | GP22/SD_CS | SD CS, R36 10K pull-up | SD chip select (high at boot) | SCH, FW `_CS = 22` |
| GP23, GP24 | — | no connection | untouched | SCH |
| GP25 | GP25/LED | **no connection** in V1.0 (vendor code drives it as "Uart_LED") | untouched | SCH vs FW |
| GP26 | GP26/ADC0 | J2.12 only | **AD KEY module 1** analog input (ADC0) | SCH |
| GP27 | GP27/ADC1 | J2.13 only | AD KEY module 2 — **disabled** (`CFG_ADKEY2_ENABLED 0`) | SCH |
| GP28 | GP28/ADC2 | J2.14 only | reserve, untouched | SCH |
| GP29 | GP29/BAT+_ADC3 | BAT+ via R20 100K / R19 100K to GND | ADC3, informational VBAT estimate (×2) | SCH |
| QSPI | — | U2 flash. Eagle symbol "W25Q128JV", PDF text "W25Q32" — **conflicting** | firmware assumes 2 MB (vendor board setting); JEDEC ID read at runtime. **Read on unit `DF63407143733134` (2026-11-25): `EF 40 17` = Winbond 64 Mbit (8 MB)**, matching neither label | SCH, SCH-PDF, `select-board.png`, firmware JEDEC read |
| RUN | RESET | SW1 (RESET), R1 10K | — | SCH |
| — | BOOT | SW2 → QSPI_CS via R6 1K | BOOTSEL entry | SCH |

## Other board facts used

* **LCD**: ILI9488 (LCD spec), 4-line SPI selected by straps IM2..IM0 = 1,1,1
  (R21/R17/R15 10K to 3V3, pull-downs NC). In SPI mode the ILI9488 needs
  18-bit pixels (3 bytes/pixel). Vendor rotation 1 = MADCTL `0x28` (MV|BGR),
  INVOFF. The LCD SDO is not wired, so the controller ID/GRAM cannot be read.
* **Two USB-C ports**: **J14** = RP2040 native USB (CDC/BOOTSEL);
  **J15** = CH340X USB-UART on UART0 (GP0/GP1). Both feed VIN through Schottky
  diodes D6/D8 and the charger U5 (4054A) through D4/D5.
* **Power**: VIN → U6 HM3416H buck → +3V3 (FB 45.3K/10K → 3.32 V nominal).
  BAT+ (J16, PH2.0) via PMOS Q19 power path. ADC_AVDD = +3V3 via R5 0R, i.e.
  **the ADC reference is the 3V3 rail** (not measured by this firmware).
* **SD**: no card-detect contact is wired (holder pin CDN has no net).
* **I2C0 (J6)** and **UART1 (J1)** connectors carry +3V3 on pin 3 and GND on
  pin 4 per schematic symbol pin numbers. Physical cavity order of the mating
  cable is **NOT verified** (task rule: check by continuity).

## AD KEY wiring used by the firmware (to be verified with a meter)

| AD KEY module pin | CrowPanel J2 pad | Silkscreen label | Note |
|---|---|---|---|
| VCC | 16 (row end) | `3.3V` | 3.3 V only. Never 5 V: the output would exceed the RP2040 ADC range. |
| GND | 15 | `GND` | shared ground |
| OUT/S | 12 | `26` | GP26/ADC0; verify output range with a meter *before* connecting |

Physical layout (BRD): J2 is a single straight row of 16 pads at 2.54 mm
pitch along the long board edge that also carries USB-C J15 (CH340). The top
silkscreen prints, pad by pad, `GP 0 1 2 3 4 5 6 7 19 20 21 26 27 28 GND 3.3V`;
the bottom silkscreen repeats `GND` and `3.3V` at pads 15/16. J2 carries no
5 V pin. USB-C J14 (native USB) sits on the short edge. This is the V1.0 design
file: confirm the labels on the unit under test match before wiring.
