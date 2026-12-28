# Meshboy documentation

| Document | What is inside |
|---|---|
| [PROJECT.md](PROJECT.md) | Goal, authors, planned features, stages and status, future improvements |
| [ARCHITECTURE.md](ARCHITECTURE.md) | How the boards and the firmware work together, radio link and game protocol |
| [HARDWARE.md](HARDWARE.md) | Boards, controllers, pins, wiring, power supply, safety |
| [Games](games/README.md) | The four games: rules, controls, points, animations |
| [SCREENS.md](SCREENS.md) | All screens of the main firmware in English and in Ukrainian |
| [DEVELOPMENT.md](DEVELOPMENT.md) | Tools, build, loading, tests |
| [REFERENCES.md](REFERENCES.md) | Links to vendor documents, manuals and datasheets |
| [THIRD_PARTY.md](THIRD_PARTY.md) | Licences of other people's work |

## Main firmware

| Document | What is inside |
|---|---|
| [README](../firmware/main/README.md) | The three modes, first start, commands, tests, known limits |
| [WIRING](../firmware/main/docs/WIRING.md) | Connecting the ThinkNode, one-time setup, what to do if it does not connect |
| [PROTOCOL](../firmware/main/docs/PROTOCOL.md) | Format of chat and game messages |
| [ACCEPTANCE](../firmware/main/docs/ACCEPTANCE.md) | Bench tests and their results |

## Diagnostic firmware

| Document | What is inside |
|---|---|
| [README](../firmware/crowpanel_diag/README.md) | Every screen and test, serial commands, recovery, known limits |
| [PIN_OWNERSHIP](../firmware/crowpanel_diag/docs/PIN_OWNERSHIP.md) | All RP2040 pins with the source of each fact |
| [ACCEPTANCE_MATRIX](../firmware/crowpanel_diag/docs/ACCEPTANCE_MATRIX.md) | Bench tests and their results |
| [EXPORT_SCHEMAS](../firmware/crowpanel_diag/docs/EXPORT_SCHEMAS.md) | Format of the files saved to the SD card |
| [TEST_VECTORS](../firmware/crowpanel_diag/docs/TEST_VECTORS.md) | Keyboard and UTF-8 test data |
| [Mascot art](../firmware/crowpanel_diag/assets/README.md) | How to change the mascot: apply an SVG or convert a PNG |
