# MESHBOY-DIAG — CrowPanel Pico 3.5" standalone acceptance firmware

Diagnostic firmware for the Elecrow **CrowPanel Pico HMI 3.5" (DIS01135P,
RP2040, 480×320 ILI9488 SPI TFT, XPT2046 resistive touch)**. It is
[stage 3](../../docs/PROJECT.md#stages-and-status) of the Meshboy project, called
**T01** in these documents, and tests the display board on its own: display,
touch, keyboard, SD, optional buttons, reset/persistence, soak, and the
**AD KEY (five buttons on one analog line) measurement + calibration workflow**.
No Meshtastic, radio or power management. Menu tile 6 is a small game. Every essential result is
shown on the screen; SD export and USB serial are optional extras.

> **Status (2026-11-25): built and host-tested only. Physical acceptance is
> NOT RUN** — see [docs/ACCEPTANCE_MATRIX.md](docs/ACCEPTANCE_MATRIX.md).
> No ADC code, timing or hardware result in this repository is a measurement.

## Safety limits

* Power the CrowPanel from one approved USB supply (USB-C **J14** = RP2040
  USB, or **J15** = CH340 serial port; both power the board). Do **not**
  connect the ThinkNode, the 18650 board, a battery or a power bank.
* AD KEY module: VCC → **3V3** (J2 pin 16), GND → GND, signal → **GP26**. Check
  the module's supply and output range with a meter *with the signal
  disconnected* before connecting it. Never feed 5 V into an RP2040 pin.
* Only GP26 (ADC0) is configured for the AD KEY. GP27 stays disabled
  (`CFG_ADKEY2_ENABLED 0`). Digital-button candidate pins are never touched
  unless listed in `src/config.h`. UART1 (GP4/GP5, ThinkNode link) is unused.
* The buzzer is a magnetic transducer on a MOSFET: the firmware forces GP14
  low at reset and only drives a 2.7 kHz PWM for ≤ 2 s.
* Remove the microSD only when no test/export is running (UNMOUNT first).
  The firmware never formats a card and never overwrites existing files.

## Hardware facts used (with evidence)

All pins come from the vendor V1.0 schematic netlist and the vendor
TFT_eSPI/factory sources; see **[docs/PIN_OWNERSHIP.md](docs/PIN_OWNERSHIP.md)**.
Short version: SPI1 shared bus GP10/11/12 for LCD (CS GP9, DC GP8, RST GP15),
XPT2046 (CS GP16, PENIRQ GP17) and microSD (CS GP22, no card-detect);
backlight GP18 (PWM), buzzer GP14, battery sense GP29 (÷2), UART0 = CH340 on
J15. The flash part is ambiguous in the vendor files (Eagle "W25Q128JV" vs PDF
"W25Q32", marketing "2 MB"); the firmware assumes 2 MB like the vendor's
Arduino setting and reports the JEDEC ID read at runtime.

## Why Pico SDK (not Arduino)

The vendor baseline is Arduino (earlephilhower arduino-pico, board "Raspberry
Pi Pico", 2 MB, 133 MHz) + TFT_eSPI 2.5.43 + LVGL 8.3.3, and a prebuilt
factory UF2. This firmware reproduces the parts of that baseline that matter
for the hardware — same pins, same ILI9488 register sequence (copied verbatim
from vendor `ILI9488_Init.h`), same rotation (`MADCTL 0x28`), same XPT2046
command sequence and pressure formula (from vendor `Touch.cpp`), same factory
touch calibration as a fallback — but is built with the plain **Pico SDK
2.3.1**, because it gives a reproducible
command-line build on macOS, full control of memory (no framebuffer, no
LVGL heap) and host-testable C. The vendor UF2 remains the reference to
establish a working panel **before** loading this firmware (step A0).

## Reproducible build (macOS)

Pinned inputs used for the delivered build:

| Component | Version / revision |
|---|---|
| pico-sdk | 2.3.1, commit `079c6f39023649b154152db30f1d781e884879bc` (`make sdk`) |
| TinyUSB (SDK submodule) | 0.18.0, `86ad6e56c1700e85f1c5678607a762cfe3aa2f47` |
| picotool (fetched by the SDK at configure time) | 2.3.1, `2041936441b48a3cc53ae3da9e805229fe8f4e18` |
| Arm GNU Toolchain | 15.3.Rel2 (`arm-none-eabi-gcc 15.3.1 20260627`, Homebrew) |
| CMake / make | 4.5.1 / Apple make |
| FatFs | R0.15 w/patch1, from arduino-pico 6.4.0, downloaded by `make fatfs` to `third_party/fatfs`; the project's `ffconf.h` is committed |
| Font | GNU Unifont subset, generated from vendor Arduino_GFX 1.4.6 by `tools/gen_font.py` |
| Mascot art | `src/gfx/img_mascot_*.c` made by `tools/gen_image.py` from `assets/mascot_kozak.svg` (`make art-svg`) or from a PNG (`make art-png`); ImageMagick 7.1.2 needed only to regenerate. How to change the picture: [assets/README.md](assets/README.md) |
| Board config | SDK `pico` (2 MB flash, W25Q080 boot2, 125 MHz) |

In the repository root, this downloads the libraries and builds the firmware
(tools: `make tools`, see the [Makefile](../../Makefile)):

```bash
make firmware
```

The same by hand, in this folder, after `make deps`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build -j8
```

Outputs: `build/meshboy_diag.uf2`, `build/meshboy_diag.uf2.sha256`,
`build/meshboy_diag.elf`. The build ID (`MESHBOY-DIAG-0.1.0-<10 hex>`) is a hash
of the source files (no timestamps, `PICO_NO_BI_PROGRAM_BUILD_DATE=1`); it is
shown on the boot screen, the Status page and in every export.

Delivered build (2026-12-20; start-up crash of the USB library avoided, see
`src/hal/usb_fix.c`; game key setup with saved key map, menu header "EPICS in IEEE
project | ee.kpi.ua"; mascot bitmaps from `assets/mascot_kozak.svg`): **build ID
`MESHBOY-DIAG-0.1.0-9c45ed026c`**, `meshboy_diag.uf2` 412 160 bytes, **SHA-256
`6d93ac5b49f8cc38690b302c82ab293263fbe9f976918eab8f43bae999d6de08`**. Two clean builds in different directories
produced the identical UF2; the binary contains no absolute paths. Any source
edit changes the build ID — compare the ID on the boot screen with the
`.sha256` of the UF2 you loaded.

The sources now also hold the screen-language tables (2026-12-21) and build
`MESHBOY-DIAG-0.1.0-7374333281` in English (SHA-256 `6d50cd80…db51c`) and
`MESHBOY-DIAG-0.1.0-0f05f444ec` in Ukrainian (SHA-256 `29cba046…9887`). Neither
has been loaded on a board yet: the bench results above are for `9c45ed026c`.

Configure fetches picotool from GitHub if no picotool 2.3.x is installed.
`make firmware` keeps it in `deps/picotool`, so this happens once; with plain
CMake pass `-DPICOTOOL_FETCH_FROM_GIT_PATH=<dir>` for the same effect.

Host tests and UI simulation (no hardware, Apple clang, ASan/UBSan):

```bash
make -C tests
```

```bash
make -C tests/sim
```

`tests` = 2817 checks over statistics, boundary derivation, overlap/gap
detection, hysteresis + debounce events, repeat layer, validation scoring,
touch least-squares + leave-one-out, UTF-8 editing/limits, SD integrity state
machine with fault injection, digital debounce, the image RLE decoder
(including CRC/length checks of the generated mascot images), and the game
logic (terrain fairness over many seeds and stages, weapons, lives) and the
game key map (defaults, one-key-per-function swaps, guided assignment).
`tests/sim` runs the real
UI/page code against a simulated framebuffer/touch/AD KEY signal, drives every
page end to end plus the splash, screensaver and a game played with simulated
AD key presses and its key setup (51 assertions) and writes 46 PNG
screenshots to
`tests/sim/out/`. Selected screens: [docs/sim-screens](docs/sim-screens).
`make test-sim` runs it in English and in Ukrainian (`tests/sim/out-uk/`); both
runs fail on text that is clipped, cut short by its buffer, missing from the
font or, in Ukrainian, left in English.

## Screen language

English by default; `MESHBOY_LANG=uk make firmware` builds the Ukrainian screens.
The texts are in `src/lang/en.h` and `src/lang/uk.h`, with the rules for editing
them at the top of `en.h`. The USB console and the reports stay English. More in
[DEVELOPMENT.md](../../docs/DEVELOPMENT.md#screen-language).

## Loading and recovery (vendor method)

1. Unplug USB. Hold **BOOT**, plug USB-C **J14** (RP2040 USB) into the Mac,
   release BOOT → drive `RPI-RP2` appears (vendor `factory_firmware/readme.md`).
   Alternatively hold BOOT and press/release RESET while connected.
2. Copy `meshboy_diag.uf2` to `RPI-RP2`. The board reboots into the firmware.
3. From a running MESHBOY-DIAG you can also reboot into BOOTSEL with
   *1 STATUS → CHECKS → BOOTSEL (UF2)* or the serial command `bootsel`.
4. To return to the vendor demo, copy `factory_firmware/PICO_3.5.ino.uf2`
   the same way.

Flash usage: program ≈ 207 KiB from `0x10000000`; saved records in the last
four 4 KiB sectors of the first 2 MB (`0x1FC000..0x1FFFFF`: game keys,
AD KEY ADC1, AD KEY ADC0, touch). Loading a
new UF2 does not erase them; a UF2 from another project may.

## Serial diagnostics (optional)

* USB-C **J14**: USB CDC (`/dev/cu.usbmodem*`).
* USB-C **J15**: CH340 → UART0 GP0/GP1, 115200 8N1 (seen as
  `/dev/cu.usbserial-130` on the bench Mac with the built-in macOS driver;
  enumerate `ls /dev/cu.*`, do not assume names). It stays connected across
  RP2040 resets and BOOTSEL, so it is the channel to watch a boot.

**Boot trace (J15 only):** from the first line of `main()`, before USB or the
display exist, the firmware prints one line per boot step, e.g.

```
[boot] main chip_reset=00010000 wd_reason=00000001 scratch4=00000000 t=1 ms
[boot] sysinfo / bus / sd_park / stdio / lcd / flash_id / touch+adkey / splash
[boot] ready (menu) t=3958 ms
```

If a boot stalls (dark screen, no USB), the last `[boot]` line names the step.
`chip_reset` is the RP2040 CHIP_RESET register (bit 16 = RESET pin, bit 8 =
power-on), `wd_reason` the watchdog REASON (non-zero = watchdog/bootrom
reboot, e.g. after a UF2 copy or the `reboot`/`bootsel` commands).

The firmware never waits for a USB host. Commands (type + Enter): `help`,
`status`, `results`, `report`, `touch-cal` (opens touch calibration),
`touch-erase`, `adk-erase`, `reboot`, `bootsel`.

## Operation

Boot splash (3 s, the existing recovery window, so boot is not slower):
build ID, reset cause, boot counter, calibration states on the left, the
project mascot on the right. **Recovery:** touching and holding anywhere for
1.5 s during this window opens touch calibration directly (needs no
calibration; uses pressure only).

**Screensaver:** after `CFG_SAVER_IDLE_S` (120 s) without activity on the main
menu, the mascot drifts across a black screen, the backlight dims to
`CFG_SAVER_BL_PCT` (20 %) and the bottom line shows uptime and the PASS/FAIL
tally. It never starts inside a test page, while any test is RUNNING, while
the panel is touched or the buzzer sounds, so it cannot disturb the soak,
AD KEY hands-off validation or backlight checks. Any touch, AD KEY event or
serial input wakes it; the waking touch is swallowed (it never presses a
tile). Set `CFG_SAVER_IDLE_S 0` to disable.

Main menu = 3×3 grid; each tile shows the summary status of its tests (NOT
RUN / RUNNING / PASS / FAIL / BLOCKED). Every page has ← BACK at the top left.

1. **System/status** — INFO: build, SDK, uptime, boot #, reset cause, board
   unique ID, flash JEDEC, actual SPI clocks, touch/AD KEY/SD states, ADC
   counters, VBAT and die-temperature *estimates* (nominal 3.3 V reference),
   RAM (static, heap, stack high-water), main-loop worst case, result counts.
   CHECKS: buzzer beep + operator answer; backlight sequence 100/50/10/off/100 %
   (off lasts 0.7 s) + answer; reset/persistence verdict; soft reboot; BOOTSEL.
2. **Display** — 12 full-screen patterns (black, white, red, green, blue,
   16 grey steps, RGB ramps, 1-px and 16-px checkerboards, 40-px grid with
   coordinate labels, 1-px edge outlines with corner coordinates, small/large
   UTF-8 text + orientation arrows). Tap right 2/3 = next, left 1/3 = previous,
   hold 1.5 s = exit. Then four YES/NO judgements and a separate dead/stuck
   pixel count (or "not inspected"). *Update-rate test*: 10 timed full-screen
   fills, then a 5 s 64×64 partial-update animation; shows ms/fill, MB/s,
   frames/s, worst frame, main-loop worst case and ADC late/dropped samples
   during the test, then asks whether the animation was clean. No performance
   target is invented: the numbers are recorded with the method.
3. **Touch** — RAW VIEW (raw x/y, Z pressure, sample spread, PENIRQ level,
   calibrated position, counters); CALIBRATE: 5 targets (4 corners inset
   40 px + centre). Each target needs a steady press (≥ 6 samples after
   dropping the first 3, ≤ 25 % outliers beyond 30 raw counts). A full affine
   least-squares fit is computed; the **leave-one-out** prediction error of
   every target must be ≤ 25 px (catches a single bad tap that a plain
   residual hides). The new transform is applied immediately but must be
   confirmed by tapping KEEP within 15 s, otherwise the previous one returns.
   SAVE writes flash only on request. VERIFY 3×3: targets at x 20/240/459,
   y 20/160/299, two rounds = 18 taps; per-target max error, mean, max and
   % within 12 px; PASS at ≥ 95 % (project target). TRACE: freehand drawing,
   press/release counts, current/max hold, tap interval; operator verdict.
4. **Keyboard** — Ukrainian ЙЦУКЕН (incl. Ґ Є І Ї, apostrophe), Latin QWERTY,
   digits/symbols (’ ʼ « » — … №), shift (one-shot), space, ⌫, CLR, ENTER.
   End-only editing, 64 code points / 192 bytes max with a visible limit
   warning. Procedure and vectors: [docs/TEST_VECTORS.md](docs/TEST_VECTORS.md).
5. **SD card** — PROBE/MOUNT (type, size, FS type FAT12/16/32/exFAT, free
   space, label), RUN TEST (16 K / 64 K / **256 K** default / 1 M): create-new
   `/PBDIAG/T####.BIN`, deterministic data written in 4 KiB chunks (one per
   loop: UI stays live), sync, close, **remount** (drops FatFs caches),
   reopen, size check, byte-by-byte comparison against independently
   regenerated data and CRC-32 of read vs written data. Reports bytes,
   durations, KiB/s, CRC and the exact failure stage/error. CANCEL, CLEANUP
   (deletes only `T####.BIN` files whose header carries this firmware's
   magic), UNMOUNT. No card → BLOCKED, everything else still works.
6. **Game: SIGNAL RUN** — an original side-scrolling cave flyer in the style
   of early-80s cave shooters, played on the AD KEY module (needs a valid
   AD KEY calibration; until then the title says so and offers OPEN 7 AD KEY).
   Default keys (K<n> = AD KEY calibration state n): **UP K2, DOWN K3,
   FIRE K4, BOMB K1, PAUSE K5**; any key starts. **KEY SETUP** on the title
   reassigns them: ASSIGN ALL asks for each function in turn (a key already
   taken in that round is refused), CHANGE reassigns one function (the
   function that had that key gets the old one, so the map stays one key per
   function), DEFAULTS restores the layout above, pressing a key shows its
   current job. SAVE stores the map in flash (`0x1FC000`) and returns to the
   title; CANCEL or header BACK discards the edits. The title shows the
   current label for each function. Fly the courier drone through procedurally generated caverns (new
   ones every game) to the relay mast at the end of each stage; shoot drones,
   bomb jammer towers, dodge ground rockets. 3 ships; a crash restarts the
   stage. AUTO-FIRE (default ON, because a resistor-ladder keypad reads one key
   at a time) and SOUND toggles on the title. The tile shows the session
   hi-score (RAM only). The game is also a practical AD KEY field check:
   latency, missed or phantom presses are obvious while playing.
   Logic: `src/core/game.c` (host-tested: fair terrain, no impossible gaps,
   ground targets on flat floor, determinism, weapons, lives); drawing:
   `src/ui/page_game.c` (no framebuffer: per-column terrain deltas plus
   composited sprites, 40 ms frames). The former *Digital buttons* page was
   removed from the menu on 2026-11-25 (no buttons are fitted); its code is
   kept unreferenced and its result row stays BLOCKED.
7. **AD KEY** — see next section.
8. **Soak** — 1/5/**30**/60 min. Cycles real page renders (menu, status,
   keyboard, AD KEY live) and a partial-update animation every 5 s, keeps ADC
   sampling and touch polling running, and every 60 s (card mounted) writes,
   verifies and deletes a 16 KiB test file. Stop: tap the bottom status bar or
   hold 3 s. PASS = full duration, 0 SD failures, 0 dropped ADC samples, no bus
   conflicts. A watchdog (5 s) turns a UI lock-up into a reset; a
   watchdog-scratch flag makes the next boot report "reset DURING SOAK" and
   mark the soak FAIL.
9. **Results/export** — on-screen table of all tests with reason, DETAILS
   (timestamps, operator confirmations, measurements), EXPORT TO SD (four files
   into a new `/PBDIAG/Snnnn`, 1 KiB chunks), PRINT TO USB. Schemas:
   [docs/EXPORT_SCHEMAS.md](docs/EXPORT_SCHEMAS.md).

## AD KEY characterisation

**Acquisition.** RP2040 ADC, explicitly 12-bit (codes 0–4095, `adc_read()`),
GP26/ADC0, **200 Hz** from a repeating-timer interrupt that only converts and
pushes `{timestamp, raw}` into a 512-entry lock-free ring. The main loop
computes the running median (window 5) as the *filtered* value, the rolling
1 s statistics, the classifier and the logs; nothing is drawn or written to SD
in the interrupt. Late (> 1.5 periods), missed (whole periods) and dropped
(ring full) samples are counted and shown. The ADC reference is the 3V3 rail
(ADC_AVDD via R5 0R); voltages are shown as *estimates* from the nominal
3300 mV unless a meter reading is entered on SETUP (then marked "measured").
VBAT and the die temperature are read every second inside the same interrupt
(the sampler is the only ADC user).

**Live page.** raw + filtered code, estimated voltage, rolling min/max/
mean/sd, the classified key (or UNKNOWN / NOT CALIBRATED), event counters and
the last event with its latency, warnings (rail clipping, noise sd > 20,
invalid calibration, missed samples, log full) and a 2 s strip chart with
the calibrated acceptance windows as coloured bands. A disconnected input can
float to plausible codes: the firmware never infers module presence.

**Setup.** Assign the physical label of each button slot (K1–K5, SW1–SW5,
UP/DOWN/LEFT/RIGHT/OK/SELECT/BACK, A–E), record the supply condition, enter
a measured 3V3 value, captures per state (3–5) and debounce (10–60 ms).

**Guided capture.** RELEASED first, then slots 1–5; for each state 3 captures
(independent presses). Per capture: hold only that button, tap START,
250 ms settle excluded, 400 samples (2 s), then n, min, max, range, mean,
median, sd, p01, p99 and clipping count with ACCEPT / RETRY / ABORT.
RELEASED is measured, never assumed to be the highest code.

**Derivation** (`src/core/adkey.c`). Captures are pooled per state (median of
capture medians, pooled sd, overall min/max/p01/p99) and sorted by code with
their labels. Neighbours must not overlap and their gap must be ≥ max(24
codes, 3 × (sd_a + sd_b)); otherwise the calibration is **INVALID** (OVERLAP /
GAP_TOO_SMALL with the two states named) and every sample stays UNKNOWN —
nothing is forced to a key. Each state's acceptance window extends a quarter
of the gap beyond its observed min/max, leaving the middle half of every gap
as an UNKNOWN guard band. Hysteresis = min(16, gap/8) keeps the current state
inside a slightly widened window. A new state must persist for the debounce
time (30 ms default) before it becomes stable; UNKNOWN for > 250 ms emits a
RELEASE + UNKNOWN fault. A held key emits exactly one PRESS, a release exactly
one RELEASE; navigation repeat (500 ms / 150 ms) is a separate layer and never
scored. Output: on-screen table (center, sd, observed range, acceptance window
ascending, boundaries, hysteresis), JSON (export) and C configuration (screen
and report). Flash save only after SAVE TO FLASH; record includes schema
version, ADC settings, supply/reference metadata, labels and CRC-32.

**Validation.** 20 presses per button in shuffled order (100 prompts), then
30 s hands-off. Each prompt's first PRESS is scored (correct / wrong), timeout
10 s or SKIP = miss, additional presses = extra events. Shows the 5×6
confusion matrix (true × predicted + MISS), per-key recognised/wrong and
mean/max transition latency (first departing sample → debounced event). PASS
= 20/20 for every key, 0 wrong, 0 extra events.

**More.** INTERFERENCE TEST (10 s baseline, then 10 s with continuous
large-area redraw + SD write/verify cycles if a card is mounted; PASS if both
phases stay inside the RELEASED window with no events), COMPARE VS SAVED
(after a RESET: one capture per state compared with the saved windows),
ERASE SAVED CAL, CLEAR SAMPLE LOG, LIVE LOGGING on/off, channel switch (only
if ADC1 is enabled at build time).

**Limitation.** Multi-button chords are unsupported: the KS0466 reference
module reports the minimum-value key when several are pressed.

## Reset and persistence procedure (R1)

Run 10 resets (RESET button) in each condition: (a) valid saved calibrations,
card inserted; (b) no card; (c) calibrations erased (`touch-erase`,
`adk-erase` or the ERASE buttons). Each time check the boot screen (reset
cause "RUN pin (RESET button)", boot counter, calibration states) and that the
menu is reachable. With missing/corrupt touch calibration the vendor default
transform is used and the menu footer says so; if it is too far off to reach
a target, use the boot hold-to-calibrate recovery or the serial command
`touch-cal`. Record the outcome with *STATUS → CHECKS → PERSIST: OK/FAIL*.
The boot counter lives in watchdog scratch registers; whether it survives a
RUN-pin reset is itself an observation to record (it resets on power-up).

## Known limitations

* **Intermittent boot hang: cause found and fixed on 2026-12-20.** On 2026-11-25 unit
  `DF63407143733134` twice stayed dark after a UF2 copy, with no USB and no UART
  reply, until RESET was pressed. Nothing was recorded then, but the same symptom on
  the same unit was caught later: TinyUSB stops the whole processor with a
  `panic()` when the computer repeats a USB request while the device connects
  ([upstream report](https://github.com/hathach/tinyusb/pull/4684)). This falls
  into the display set-up, hence the dark screen. Found with the main firmware,
  which saved the panic message: 5 crashes in 65 restarts behind a USB hub, none
  in 40 on a direct port. `src/hal/usb_fix.c` makes the library ignore the
  leftover answer instead. Both firmwares use it.
* Physical acceptance not yet run (see the acceptance matrix); SPI clocks (LCD 62.5 MHz as in the vendor build, SD
  12.5 MHz, touch 1.95 MHz), touch thresholds and timing defaults may need
  adjustment after the first bench session (`src/config.h`).
* LCD has no readable ID (SDO not wired); the controller identity rests on
  the LCD specification and vendor configuration.
* The RAM sample log holds 8192 samples; a full calibration uses ≈ 7200, so
  clear the log before validation if its samples are needed in the CSV.
* No RTC: file timestamps are fixed to 2026-01-01 by FatFs; CSV times are
  uptime.
* Flash writes block interrupts for tens of milliseconds; ADC samples falling
  in that window are counted as late/missed.
* SD hot-removal and power loss during writes are not handled (not required at
  this stage); use disposable media for any fault-injection test.

## Repository layout

```
CMakeLists.txt, pico_sdk_import.cmake, cmake/gen_build_info.cmake
src/board.h, src/config.h          pin map (with evidence), tunables
src/core/                          hardware-independent, host-tested logic
src/hal/                           SPI bus, ILI9488, XPT2046, SD, FatFs glue,
                                   ADC sampler, PWM outputs, flash records, sysinfo
src/gfx/                           text/graphics without framebuffer, font
src/ui/                            page framework, touch input, pages, app loop
src/report.c                       report / CSV / JSON generation
third_party/fatfs/                 project ffconf.h; FatFs R0.15 is downloaded here
tools/gen_font.py                  font subset generator
tools/gen_image.py                 SVG/PNG -> 16-level RLE C image (splash/screensaver)
assets/                            mascot source art (see assets/README.md)
tests/                             unit tests (host); tests/sim UI simulator
docs/                              pin matrix, acceptance matrix, schemas, vectors
```
