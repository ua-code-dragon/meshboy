# Acceptance matrix — T01 standalone CrowPanel

Status as delivered on 2026-11-25: **no physical test has been executed**.
The firmware was built and exercised only on the development host (unit tests
and a UI simulation with synthetic inputs). Per the project policy, nothing
below is marked PASS on the strength of compilation or simulation.

Fill the *Physical* columns on the bench. Record for every run: test ID,
date/time, PCB revision as printed on the board, firmware build ID (Status
page / boot screen), supply (which USB-C port, charger model), wiring, the
expected and actual outcome, measurements and evidence (photo / export
directory `/PBDIAG/Snnnn`).

| ID | Test (firmware page) | Procedure / pass criterion | Automated host evidence | Physical result |
|---|---|---|---|---|
| A0 | Vendor baseline | Flash `factory_firmware/PICO_3.5.ino.uf2` (SHA-256 `0e37d8c4…94df`), confirm the vendor demo runs (display, touch) | — | **NOT RUN** |
| A1 | Build + load | `meshboy_diag.uf2` (SHA-256 `6d93ac5b…de08`) copied in BOOTSEL; boot splash shows `MESHBOY-DIAG-0.1.0-9c45ed026c`; J15 boot trace ends `[boot] ready`; Status → ADC `dropped 0` after boot | 0 warnings; two clean builds bit-identical | **NOT RUN** |
| S1 | 1 Status | build ID, uptime, reset cause, boot #, JEDEC ID, SPI clocks, storage and calibration states shown | sim screenshot | **NOT RUN** |
| S2 | Buzzer | BEEP → operator hears 2.7 kHz → HEARD: YES | sim | **NOT RUN** |
| S4 | Boot splash | mascot drawn without tearing/garbage, text readable, countdown runs, boot continues to the menu after 3 s; hold-to-recalibrate still works (T5) | sim screenshot; image CRC/length unit tests | **NOT RUN** |
| S5 | Screensaver | idle 2 min on menu → mascot drifts, backlight dims; tap wakes, menu redrawn, the tap does NOT open a tile; does not start inside AD KEY page or during soak | sim (11 assertions incl. swallowed wake tap, AD KEY wake) | **NOT RUN** |
| S3 | Backlight | sequence 100→50→10→off→100 % visible → DIMMED: YES | sim | **NOT RUN** |
| D1 | 2 Display patterns | operator: colours, landscape 480×320 orientation, 4 edges, no corruption = YES; dead pixels recorded separately | sim (all 12 patterns render, no out-of-window writes under ASan) | **NOT RUN** |
| D2 | 2 Update rate | numbers recorded (fill ms, fps, loop max, ADC late/drops) + operator "animation clean" | sim (timing meaningless in sim) | **NOT RUN** |
| T1 | 3 Touch raw | raw x/y/z, spread, PENIRQ change with contact | sim | **NOT RUN** |
| T2 | 3 Touch calibration | 5 targets, leave-one-out error ≤ 25 px, KEEP within 15 s, SAVE | unit tests (LSQ, LOO detects 54 px bad tap); sim flow PASS | **NOT RUN** |
| T3 | 3 Touch verify 3×3 | ≥ 95 % of 18 taps within 12 px (project target, not vendor spec); report measured error otherwise | unit tests; sim PASS (synthetic panel) | **NOT RUN** |
| T4 | 3 Trace/drag/hold/taps | continuous trace, correct release, hold duration, repeated taps counted; operator TRACE OK | sim | **NOT RUN** |
| T5 | Calibration recovery | corrupt/erase cal → boot shows "NOT CALIBRATED: vendor default"; hold touch at boot → calibration starts | sim (recovery entry, release-first guard) | **NOT RUN** |
| K1 | 4 Keyboard | reference phrase entered, corrected, layouts switched, MATCH + operator confirm | unit vectors (docs/TEST_VECTORS.md); sim | **NOT RUN** |
| C1 | 5 SD no card | BLOCKED / NO CARD, all other tests usable | sim | **NOT RUN** |
| C2 | 5 SD integrity | 256 KiB create-new, sync/close, remount, size + byte compare + CRC-32 equal | unit tests incl. fault injection (write/short write/sync/remount/size/corrupt byte/short read/cancel) | **NOT RUN** |
| C3 | 5 SD cleanup | deletes only `/PBDIAG/T####.BIN` with firmware header; other files untouched | unit test (header check) | **NOT RUN** |
| B1 | Digital buttons (removed from the menu 2026-11-25; tile 6 is now the game) | BLOCKED until pins configured; then 50 presses/button observed = expected | debounce unit tests (bounce, 50 presses, hold, repeat) | **BLOCKED** (no buttons configured) |
| G1 | 6 Game (SIGNAL RUN) | needs valid AD KEY cal; any key starts; default keys UP K2, DOWN K3, FIRE K4, BOMB K1, PAUSE K5 respond without missed or phantom presses; KEY SETUP: ASSIGN ALL + SAVE, then reboot → title shows the saved keys and they work; CANCEL leaves keys unchanged; crash costs a ship; BACK returns to the menu with the hi-score on tile 6; no visual tearing of cave walls | unit tests (terrain fairness, weapons, lives, pause); sim: started, steered and cleared stage 1 with simulated AD keys; key setup ASSIGN ALL / CHANGE / CANCEL / DEFAULTS / SAVE (flash record checked) | **NOT RUN** |
| K2 | 7 AD KEY wiring | meter: module VCC = 3V3, output range within 0..3.3 V **before** connecting GP26 | — | **NOT RUN** |
| K3 | 7 AD KEY live | raw/filtered, rolling stats, chart, warnings; rate 200 Hz, late/miss/drop counters | sim | **NOT RUN** |
| K4 | 7 AD KEY capture + derive | 6 states × 3 captures × 400 samples; VALID, no overlap; table + JSON + C | unit tests (derive, overlap, gap, missing/too few) ; sim PASS on synthetic clusters | **NOT RUN** |
| K5 | 7 AD KEY validation | 20 presses per key + 30 s hands-off: 20/20 each, 0 wrong, 0 extra | unit tests (scoring, miss, wrong, extra); sim PASS | **NOT RUN** |
| K6 | 7 AD KEY interference | values stay inside RELEASED window and 0 events during redraw + SD load | — | **NOT RUN** |
| K7 | 7 AD KEY repeat after reset | after RESET: COMPARE VS SAVED, every state inside saved window | — | **NOT RUN** |
| R1 | Reset ×10 (valid cal / no card / missing cal) | boots every time, calibration state as expected, UI reachable (recovery path for bad cal) | — | **NOT RUN** |
| P1 | 8 Soak 30 min | completes; 0 SD errors, 0 dropped ADC samples, no reset (a reset during soak is flagged at next boot) | sim 1-min soak PASS | **NOT RUN** |
| E1 | 9 Export | 4 files in new `/PBDIAG/Snnnn`, readable on PC | report generator exercised in sim | **NOT RUN** |

## Bench log

| Date | Test | Unit, build, supply | What was done and seen | Result |
|---|---|---|---|---|
| 2026-12-20 | A1, partly | `DF63407143733134`, `MESHBOY-DIAG-0.1.0-3690167430`, USB-C J14 from a Mac | Loaded over the previous build with the `bootsel` command and a UF2 copy. USB was back within 5 s. The build ID and source hash read over USB match the repository. Saved touch and AD KEY calibrations were kept. 5 more `reboot` restarts without a hang, each with 0 dropped and 0 late ADC samples | Not finished: the J15 boot trace has not been checked |
| 2026-12-20 | S4 and S5, picture only | Same unit, build and supply | The operator looked at the new mascot, made from the SVG, on the display and reported that it looks good | Not finished: the other points of S4 and S5 have not been checked |
| 2026-12-20 | A1, partly | Same unit and supply, `MESHBOY-DIAG-0.1.0-a8372ba3fc` with the thumbs-up mascot | Before loading: up for 35 min after a RESET, 0 of 428 432 ADC samples dropped or late, boot counter back at 1 after the RESET. Loaded the same way. Build ID correct, calibrations kept, 3 `reboot` restarts without a hang, 0 dropped and 0 late ADC samples | Not finished: the J15 boot trace has not been checked |
| 2026-12-20 | S4 and S5, picture only | Same unit, build and supply | The operator looked at the thumbs-up mascot on the display and reported that it looks good | Not finished: the other points of S4 and S5 have not been checked |
| 2026-12-20 | A1, partly | Same unit, `MESHBOY-DIAG-0.1.0-9c45ed026c` with the USB fix, behind a USB hub on a Mac | 60 `reboot` restarts: back on USB every time, build ID and 0 dropped ADC samples read after each. Four starts took 1.7 to 1.8 s instead of 0.6 s: the situation that used to stop the board. Calibrations kept | Not finished: the J15 boot trace has not been checked |

Host evidence commands: `make -C tests` (2817 checks) and `make -C tests/sim`
(51 end-to-end UI flow assertions, 46 screenshots).
