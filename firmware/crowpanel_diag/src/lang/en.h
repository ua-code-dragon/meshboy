#ifndef LANG_EN_H
#define LANG_EN_H
/*
 * English on-screen text, the default language. uk.h has the same keys in the
 * same order. See lang.h for how a language is chosen.
 *
 * Rules, checked by tools/check_lang.py (runs with `make test`):
 *  - One  #define TXT_NAME "text"  per line. Adjacent literals are joined.
 *  - Every language has the same printf conversions in the same order.
 *  - Room on the screen: a letter is 8 px wide, a wide symbol 16 px. A
 *    translation may be as wide as the English text, or as wide as the note
 *    max N  on the English line says: N columns of 8 px, the room the layout
 *    has (at text scale 2 a column is 16 px, so N is half the pixels / 8).
 *    Word-wrapped text carries the note  wrap  instead.
 *    In a printf text the checker does not count the conversions, so there
 *    N is the room minus the widest numbers and names filled in.
 *  - Text is UTF-8: a Cyrillic letter takes 2 bytes, so a buffer that holds
 *    formatted text needs twice the bytes of its English letters.
 *  - In uk.h, a text that stays as in English (a name, a unit, a pin) carries
 *    the note  same .
 */

/* ------------------------------------------------------------ shared */
#define TXT_BACK "\xE2\x86\x90 BACK" /* max 10 */
/* test status as shown on the screen; the reports keep results_status_name() */
#define TXT_ST_NOT_RUN "NOT RUN" /* max 13 */
#define TXT_ST_RUNNING "RUNNING" /* max 13 */
#define TXT_ST_PASS "PASS" /* max 13 */
#define TXT_ST_FAIL "FAIL" /* max 13 */
#define TXT_ST_BLOCKED "BLOCKED" /* max 13 */
#define TXT_ST_SKIPPED "SKIPPED" /* max 13 */

/* ------------------------------------------------- ui/page_menu.c */
/* tiles 154 px wide: 19 columns */
#define TXT_MENU_STATUS "1 SYSTEM / STATUS" /* max 18 */
#define TXT_MENU_DISPLAY "2 DISPLAY" /* max 18 */
#define TXT_MENU_TOUCH "3 TOUCH" /* max 18 */
#define TXT_MENU_KEYBOARD "4 KEYBOARD" /* max 18 */
#define TXT_MENU_SD "5 SD CARD" /* max 18 */
#define TXT_MENU_GAME "6 GAME" /* max 18 */
#define TXT_MENU_ADKEY "7 AD KEY" /* max 18 */
#define TXT_MENU_SOAK "8 SOAK" /* max 18 */
#define TXT_MENU_RESULTS "9 RESULTS/EXPORT" /* max 18 */
/* status line of a tile: 142 px, 17 columns */
#define TXT_MENU_HISCORE "HI %06lu" /* max 17 */
#define TXT_MENU_NEEDS_ADKEY "NEEDS AD KEY" /* max 17 */
#define TXT_MENU_COUNTS "P%d F%d B%d N%d" /* max 15 */
#define TXT_MENU_PASS_OF "PASS %d/%d" /* max 13 */
/* after FW_NAME (12 letters) in the header, clear of the clock at x=396 */
#define TXT_MENU_TITLE " - EPICS in IEEE project | ee.kpi.ua" /* max 36 */
#define TXT_MENU_TOUCH_UNCAL "Touch NOT calibrated (vendor default). Calibrate: 3 TOUCH" /* max 59 */

/* ----------------------------------------------- ui/page_status.c */
/* header: from x=94 to the clock at x=396 */
#define TXT_STATUS_TITLE "1 SYSTEM / STATUS" /* max 36 */
/* tabs 86 px */
#define TXT_STATUS_INFO "INFO" /* max 10 */
#define TXT_STATUS_CHECKS "CHECKS" /* max 10 */
/* buttons 150 px: 18 columns, 140 px: 17 */
#define TXT_STATUS_BEEP "BEEP 2.7 kHz" /* max 18 */
#define TXT_STATUS_HEARD_YES "HEARD: YES" /* max 17 */
#define TXT_STATUS_HEARD_NO "HEARD: NO" /* max 18 */
#define TXT_STATUS_BL_TEST "BACKLIGHT TEST" /* max 18 */
#define TXT_STATUS_DIMMED_YES "DIMMED: YES" /* max 17 */
#define TXT_STATUS_NO_CHANGE "NO CHANGE" /* max 18 */
#define TXT_STATUS_PERSIST_OK "PERSIST: OK" /* max 18 */
#define TXT_STATUS_PERSIST_FAIL "PERSIST: FAIL" /* max 17 */
#define TXT_STATUS_REBOOT "SOFT REBOOT" /* max 18 */
#define TXT_STATUS_BOOTSEL "BOOTSEL (UF2)" /* max 17 */
/* left of the tabs, 288 px; %s is the language code */
#define TXT_STATUS_LANG "Language: English (%s)" /* max 34 */
/* INFO lines: 58 columns with the values; a longer line ends in "..." */
#define TXT_STATUS_BUILD "Build %s" /* max 29 */
#define TXT_STATUS_UPTIME "Uptime %lus  boot #%lu  reset: %s" /* max 28 */
#define TXT_STATUS_BOARD "Board CrowPanel 3.5 DIS01135P  ID %s" /* max 42 */
#define TXT_STATUS_FLASH "Flash JEDEC %02X %02X %02X %s %lu KiB (FW uses 2048)" /* max 37 */
#define TXT_STATUS_LCD "LCD ILI9488 SPI1 %lu.%02lu MHz MADCTL 0x28 480x320" /* max 54 */
#define TXT_STATUS_TOUCH "Touch XPT2046 %lu kHz: %s" /* max 21 */
#define TXT_STATUS_SD "SD %s (%lu kHz/%lu kHz): %s"
#define TXT_STATUS_ADC "ADC %luHz n=%lu drop=%lu late=%lu miss=%lu" /* max 40 */
#define TXT_STATUS_VBAT "VBAT~%.2f V  Tdie~%.1f C (est., nominal Vref)" /* max 49 */
#define TXT_STATUS_RAM "RAM static %lu KiB heap %lu B stack max %lu/%lu B" /* max 40 */
#define TXT_STATUS_LOOP "Loop max %lu us (ever %lu us)  bus conflicts %lu" /* max 45 */
#define TXT_STATUS_RESULTS "Results: PASS %d  FAIL %d  BLOCKED %d  NOT RUN %d" /* max 53 */
/* CHECKS view */
#define TXT_STATUS_BUZZER_HINT "Buzzer (GP14->Q2->B1, schematic): operator must hear it" /* max 59 */
#define TXT_STATUS_BUZZER_ST "Buzzer: %s" /* max 14 */
#define TXT_STATUS_BL_ST "Backlight: %s" /* max 15 */
#define TXT_STATUS_RESET_HINT1 "Reset test (README): RESET 10x per condition; check" /* max 58 */
#define TXT_STATUS_RESET_HINT2 "boot screen + INFO each time, then record:" /* max 58 */
#define TXT_STATUS_BL_ASK "Did brightness step 100->50->10->off->100 %? Answer above." /* max 59 */
#define TXT_STATUS_BEEP_FIRST "Press BEEP first." /* max 59 */
#define TXT_STATUS_BL_FIRST "Run BACKLIGHT TEST first." /* max 59 */
#define TXT_STATUS_BOOTSEL_MSG "BOOTSEL: copy a .uf2 to the RPI-RP2 drive" /* max 57 */
/* test reasons (results page; reason[96] bytes) */
#define TXT_STATUS_LEFT "left before answer" /* max 28 */
#define TXT_STATUS_AWAITING "awaiting operator" /* max 28 */
#define TXT_STATUS_SEQ_RUNNING "sequence running" /* max 28 */
#define TXT_STATUS_OPERATOR "operator: %s"
#define TXT_STATUS_HEARD "heard 2.7 kHz beep" /* max 28 */
#define TXT_STATUS_NO_SOUND "no sound" /* max 28 */
#define TXT_STATUS_DIMMING_SEEN "PWM dimming visible (GP18)" /* max 28 */
#define TXT_STATUS_NO_DIMMING "no brightness change" /* max 28 */
#define TXT_STATUS_RESET_REASON "operator after %lu boots; last: %s" /* max 32 */

/* ---------------------------------------------- ui/page_results.c */
#define TXT_RES_TITLE "9 RESULTS / EXPORT" /* max 36 */
#define TXT_RES_TITLE_DETAILS "9 RESULTS - details" /* max 36 */
#define TXT_RES_TITLE_EXPORT "9 RESULTS - export" /* max 36 */
/* buttons 150 px: 18 columns, 170 px: 21, 144 px: 17 */
#define TXT_RES_DETAILS "DETAILS" /* max 18 */
#define TXT_RES_EXPORT "EXPORT TO SD" /* max 21 */
#define TXT_RES_USB "PRINT TO USB" /* max 17 */
#define TXT_RES_PREV "PREV" /* max 18 */
#define TXT_RES_NEXT "NEXT" /* max 18 */
#define TXT_RES_TO_LIST "BACK TO LIST" /* max 17 */
#define TXT_RES_DONE "DONE" /* max 17 */
/* details: name (max 20), status (max 13) and seconds in 476 px */
#define TXT_RES_DETAIL_HEAD "%s: %s @%lus" /* max 19 */
/* export, 460 px: 57 columns */
#define TXT_RES_EXPORT_ROW "%-22s %8lu bytes %s" /* max 17 */
#define TXT_RES_WRITING "writing..." /* max 10 */
#define TXT_RES_FAILED "EXPORT FAILED (%s): %s" /* max 26 */
/* the operation in EXPORT FAILED */
#define TXT_RES_OP_OPEN "open" /* max 12 */
#define TXT_RES_OP_WRITE "write" /* max 12 */
#define TXT_RES_OP_CLOSE "close" /* max 12 */
#define TXT_RES_OP_SESSION_DIR "session dir" /* max 12 */
#define TXT_RES_NO_CARD "BLOCKED: no card (%s); results stay on screen" /* max 44 */
#define TXT_RES_DIR "Directory %s (new per session)" /* max 44 */
#define TXT_RES_WRITING_MSG "Writing in 1 KiB chunks; do not remove the card." /* max 57 */
#define TXT_RES_COMPLETE "Exported to %s. Safe to remove after DONE." /* max 44 */
#define TXT_RES_CANCELLED "Export cancelled; partial files remain." /* max 57 */
#define TXT_RES_PRINTED "Report printed on USB CDC + UART0 (CH340, J15)." /* max 59 */

/* ------------------------------------------------- core/results.c */
/* test names on the results page: 20 columns (22 in English) */
#define TXT_TEST_DISPLAY "Display patterns" /* max 20 */
#define TXT_TEST_DISPLAY_SPEED "Display update rate" /* max 20 */
#define TXT_TEST_BACKLIGHT "Backlight PWM" /* max 20 */
#define TXT_TEST_BUZZER "Buzzer" /* max 20 */
#define TXT_TEST_TOUCH_CAL "Touch calibration" /* max 20 */
#define TXT_TEST_TOUCH_VERIFY "Touch 3x3 verify" /* max 20 */
#define TXT_TEST_TOUCH_TRACE "Touch drag/hold/taps" /* max 20 */
#define TXT_TEST_KEYBOARD "Keyboard UA/Latin" /* max 20 */
#define TXT_TEST_SD "SD integrity" /* max 20 */
#define TXT_TEST_DIGITAL_BTN "Digital buttons" /* max 20 */
#define TXT_TEST_ADKEY_CAL "AD KEY calibration" /* max 20 */
#define TXT_TEST_ADKEY_VALID "AD KEY validation" /* max 20 */
#define TXT_TEST_ADKEY_INTERF "AD KEY interference" /* max 20 */
#define TXT_TEST_ADKEY_REPEAT "AD KEY reset repeat" /* max 20 */
#define TXT_TEST_RESET "Reset/persistence" /* max 20 */
#define TXT_TEST_SOAK "Soak" /* max 20 */

/* ---------------------------------------------------- ui/app.c (both firmwares) */
/* SD state: status page, results export, SD page */
#define TXT_APP_SD_NO_CARD "NO CARD" /* max 13 */
#define TXT_APP_SD_MOUNTED "MOUNTED" /* max 13 */
#define TXT_APP_SD_ERROR "ERROR" /* max 13 */
#define TXT_APP_SD_NOT_PROBED "NOT PROBED" /* max 13 */
/* the last SD error (status page, SD page); app_sd_last_error() stays English */
#define TXT_APP_SD_ERR_NOT_PROBED "not probed" /* max 16 */
#define TXT_APP_SD_ERR_NONE "none" /* max 16 */
#define TXT_APP_SD_ERR_NO_CARD "no card detected (CMD0 no response)" /* max 38 */
/* operation, FatFs error name (a code, stays), number, card error (sd_err_text) */
#define TXT_APP_SD_ERR_FMT "%s: %s (%d), card: %s" /* max 15 */
/* the operations app_sd_error() is given, in the error text */
#define TXT_APP_OP_MOUNT "mount" /* max 16 */
#define TXT_APP_OP_MKDIR "mkdir" /* max 16 */
#define TXT_APP_OP_MKDIR_SESSION "mkdir session" /* max 16 */
#define TXT_APP_OP_MKDIR_PATH "mkdir %s" /* max 16 */
#define TXT_APP_OP_GETFREE "getfree" /* max 16 */

/* -------------------------------------------- hal/sysinfo.h, main.c */
/* reset cause: splash 33 columns, status line, test reasons */
#define TXT_SYS_RESET_LOCKUP "WATCHDOG TIMEOUT (lockup)" /* max 29 */
#define TXT_SYS_RESET_SOFT "soft reboot (watchdog_reboot)" /* max 29 */
#define TXT_SYS_RESET_PIN "RUN pin (RESET button)" /* max 29 */
#define TXT_SYS_RESET_DEBUGGER "debugger (PSM restart)" /* max 29 */
#define TXT_SYS_RESET_POWER "power-on/brown-out" /* max 29 */
#define TXT_SYS_RESET_UNKNOWN "unknown" /* max 29 */
/* flash maker on the status page when it is not a name */
#define TXT_SYS_FLASH_NOT_READ "not read" /* max 12 */
#define TXT_SYS_FLASH_OTHER "other" /* max 12 */
/* soak test reason after a reset during the soak (main.c of both firmwares) */
#define TXT_SYS_SOAK_RESET "reset during soak: %s" /* max 28 */

/* ---------------------------------------------------- hal/persist.h */
/* flash record status for the screen (persist_status_text) */
#define TXT_SYS_PERSIST_OK "OK" /* max 13 */
#define TXT_SYS_PERSIST_EMPTY "EMPTY" /* max 13 */
#define TXT_SYS_PERSIST_CORRUPT "CORRUPT" /* max 13 */
#define TXT_SYS_PERSIST_WRONG_VERSION "WRONG VERSION" /* max 13 */
#define TXT_SYS_PERSIST_WRITE_FAILED "WRITE FAILED" /* max 13 */
#define TXT_SYS_PERSIST_VERIFY_FAILED "VERIFY FAILED" /* max 13 */

/* ---------------------------------------------- ui/page_buttons.c */
#define TXT_BTN_TITLE "6 DIGITAL BUTTONS" /* max 36 */
/* buttons 60 px: 7 columns; 110, 112, 114 px: 13, 13, 14 */
#define TXT_BTN_DB_MINUS "DB-" /* max 7 */
#define TXT_BTN_DB_PLUS "DB+" /* max 7 */
#define TXT_BTN_RESET "RESET COUNTS" /* max 13 */
#define TXT_BTN_OK "COUNTS OK" /* max 13 */
#define TXT_BTN_BAD "MISMATCH" /* max 14 */
/* 468 px: 58 columns with the numbers */
#define TXT_BTN_SETTINGS "Debounce %lu ms, repeat %d/%d ms, target %d presses each." /* max 48 */
/* column heads over the numbers: each ends where its column ends */
#define TXT_BTN_COLUMNS "GPIO raw deb press  rel  rep  hold  last  max  edges" /* max 58 */
#define TXT_BTN_NOT_AUDITED "GP%-2u not in audited list: ignored" /* max 54 */
#define TXT_BTN_OPERATOR "operator: %s"
#define TXT_BTN_MATCH "observed = expected" /* max 28 */
#define TXT_BTN_MISMATCH "count mismatch" /* max 28 */
#define TXT_BTN_DETAIL "%s debounce %lu ms" /* max 20 */
/* no buttons configured: 470 px, 58 columns */
#define TXT_BTN_BLOCKED "BLOCKED: no digital buttons configured." /* max 58 */
#define TXT_BTN_PINS1 "Candidate pins GP2, GP3, GP6, GP7, GP19 (header J2 only)" /* max 58 */
#define TXT_BTN_PINS2 "are left untouched until wiring is approved." /* max 58 */
#define TXT_BTN_ENABLE1 "To enable: set CFG_DIGITAL_BUTTONS / _COUNT in" /* max 58 */
#define TXT_BTN_ENABLE2 "src/config.h (buttons to GND, internal pull-up)," /* max 58 */
#define TXT_BTN_ENABLE3 "rebuild and reflash. BOOT/RESET are not game keys." /* max 58 */
/* test reason, also set by main.c */
#define TXT_BTN_NONE "no buttons configured (config.h)" /* max 40 */

/* ---------------------------------------------------- ui/splash.c */
/* text column 280 px: 35 columns (indented values 33) */
#define TXT_SPLASH_BOOT "Boot #%lu, reset cause:" /* max 32 */
#define TXT_SPLASH_TOUCH "Touch:" /* max 35 */
#define TXT_SPLASH_SOAK "! last boot reset DURING SOAK" /* max 35 */
#define TXT_SPLASH_RECOVERY1 "RECOVERY: touch & hold anywhere" /* max 35 */
#define TXT_SPLASH_RECOVERY2 "to start touch calibration." /* max 35 */
#define TXT_SPLASH_COUNTDOWN "continuing in %lu.%lu s" /* max 32 */
#define TXT_SPLASH_HOLDING "holding... %lu ms (z=%u)" /* max 26 */

/* ----------------------------------------------- ui/screensaver.c */
/* after FW_NAME (12 letters), 472 px with the numbers */
#define TXT_SAVER_CAPTION "  up %lu:%02lu:%02lu  PASS %d FAIL %d  - touch to wake" /* max 37 */

/* ---------------------------------------------- ui/page_display.c */
/* header: the title starts at x=94, clear of the clock at x=396 */
#define TXT_DISP_TITLE "2 DISPLAY" /* max 37 */
#define TXT_DISP_JUDGE_TITLE "2 DISPLAY - operator judgement" /* max 37 */
#define TXT_DISP_SPEED_TITLE "2 DISPLAY - update rate (measured)" /* max 37 */
/* buttons 210 px wide: 26 columns */
#define TXT_DISP_PATTERNS "PATTERNS + JUDGEMENT" /* max 26 */
#define TXT_DISP_SPEED "UPDATE-RATE TEST" /* max 26 */
#define TXT_DISP_ANIM_OK "ANIMATION CLEAN" /* max 26 */
#define TXT_DISP_ANIM_BAD "STALE/TEARING SEEN" /* max 26 */
/* help on the menu, three lines from x=20 */
#define TXT_DISP_HELP1 "Patterns: tap RIGHT 2/3 = next, LEFT 1/3 = previous," /* max 57 */
#define TXT_DISP_HELP2 "hold 1.5 s anywhere = exit. Inspect each pattern, then" /* max 57 */
#define TXT_DISP_HELP3 "answer the judgement questions (operator decision)." /* max 57 */
/* last results, 55 columns: status (13) and reason (28) follow */
#define TXT_DISP_PAT_STATUS "Patterns: %s %s" /* max 20 */
#define TXT_DISP_SPEED_STATUS "Update rate: %s %s" /* max 20 */
/* pattern labels */
#define TXT_DISP_EDGES "1px white / red / green outlines at the very edge" /* max 56 */
#define TXT_DISP_FONT_SMALL "Small 8x16: The quick brown fox 0123456789" /* max 57 */
/* text scale 2 from x=10 */
#define TXT_DISP_FONT_LARGE "Large x2: MESHBOY" /* max 29 */
#define TXT_DISP_TOP "\xE2\x86\x91 TOP of image (landscape, vendor rotation 1)" /* max 57 */
#define TXT_DISP_LEFT_RIGHT "\xE2\x86\x90 LEFT edge              RIGHT edge \xE2\x86\x92" /* max 57 */
#define TXT_DISP_BOTTOM "\xE2\x86\x93 BOTTOM" /* max 57 */
/* judgement: questions in 320 px, left of the YES/NO buttons */
#define TXT_DISP_Q_COLOUR "Colours correct (black/white/R/G/B)?" /* max 40 */
#define TXT_DISP_Q_ORIENT "Landscape 480x320, labels upright?" /* max 40 */
#define TXT_DISP_Q_EDGES "All 4 edges visible, outline complete?" /* max 40 */
#define TXT_DISP_Q_CLEAN "No corruption/stale areas/flicker?" /* max 40 */
/* YES/NO buttons 70 px wide: 8 columns; also the answer below a question */
#define TXT_DISP_YES "YES" /* max 8 */
#define TXT_DISP_NO "NO" /* max 8 */
#define TXT_DISP_NOT_INSPECTED "NOT INSPECTED" /* max 13 */
#define TXT_DISP_SAVE "SAVE JUDGEMENT" /* max 24 */
/* 200 px, the answer (YES/NO, 3 columns) follows */
#define TXT_DISP_ANSWER "answer: %s" /* max 22 */
/* 190 px, left of the "-" button */
#define TXT_DISP_DEAD "Dead/stuck pixels:" /* max 23 */
/* between the "-" and "+" buttons: 54 px */
#define TXT_DISP_DEAD_NI " n/i" /* max 6 */
/* footer, drawn across the bottom of the SAVE button: keep it short */
#define TXT_DISP_ANSWER_ALL "Answer all four questions first."
/* results: reasons, 26 columns on the results list (Ukrainian status column) */
#define TXT_DISP_EXITED "patterns exited before judgement" /* max 26 */
#define TXT_DISP_SHOWN "patterns shown" /* max 26 */
#define TXT_DISP_MEASURING "measuring" /* max 26 */
#define TXT_DISP_CLEAN "measured; operator: clean" /* max 26 */
#define TXT_DISP_ARTEFACTS "operator: artefacts seen" /* max 26 */
#define TXT_DISP_ALL_OK "operator: all checks OK" /* max 26 */
#define TXT_DISP_DEFECT "operator reported a defect" /* max 26 */
#define TXT_DISP_LEFT "left before judgement" /* max 26 */
/* results: details, two lines (here broken after a "; ", 55 columns each) */
#define TXT_DISP_SPEED_DETAIL "fill %.1f ms @%lu Hz SPI; anim %.1f fps; loop max %lu us" /* max 80 */
#define TXT_DISP_DETAIL_NI "colour=%d orient=%d edges=%d clean=%d; dead pixels: not inspected" /* max 100 */
#define TXT_DISP_DETAIL_DEAD "colour=%d orient=%d edges=%d clean=%d; dead/stuck pixels observed: %d (recorded separately)" /* max 100 */
/* update-rate test: from x=8, 59 columns with the numbers */
#define TXT_DISP_ANIM_HINT "Partial-update animation 5 s: watch for stale rectangles" /* max 59 */
#define TXT_DISP_SPI_CLOCK "SPI clock (actual): %lu.%02lu MHz, 3 bytes/pixel" /* max 54 */
/* 20 digits in the simulation (0.0, 999999.9, 460800.00) */
#define TXT_DISP_FILL "Full-screen fill: %.1f ms (%.1f fills/s, %.2f MB/s)" /* max 39 */
#define TXT_DISP_FILL_HOW "  method: mean of 10 fills timed by time_us_64()" /* max 59 */
#define TXT_DISP_ANIM "Partial 64x64 animation: %.1f frames/s, worst frame %lu us" /* max 49 */
#define TXT_DISP_ANIM_HOW "  method: frames counted over 5 s, 1 frame per loop" /* max 59 */
#define TXT_DISP_LOOP "Main loop worst during animation: %lu us" /* max 52 */
#define TXT_DISP_ADC "ADC during test: +%lu late, +%lu dropped samples" /* max 51 */
#define TXT_DISP_ASK1 "Operator: was the animation clean (no stale" /* max 59 */
#define TXT_DISP_ASK2 "rectangles, smearing or tearing artefacts)?" /* max 59 */

/* --------------------------------------------------- ui/page_sd.c */
#define TXT_SD_TITLE "5 SD CARD (non-destructive)" /* max 37 */
/* buttons 114 px wide: 14 columns */
#define TXT_SD_MOUNT "PROBE/MOUNT" /* max 14 */
#define TXT_SD_RUN "RUN TEST" /* max 14 */
#define TXT_SD_CANCEL "CANCEL" /* max 14 */
#define TXT_SD_CLEANUP "CLEANUP" /* max 14 */
#define TXT_SD_UNMOUNT "UNMOUNT" /* max 14 */
/* size buttons 74 px wide: 9 columns */
#define TXT_SD_16K "16K" /* max 9 */
#define TXT_SD_64K "64K" /* max 9 */
#define TXT_SD_256K "256K" /* max 9 */
#define TXT_SD_1M "1M" /* max 9 */
/* card line, 58 columns: state (13) and card type or error follow */
#define TXT_SD_CARD "Card: %s  %s" /* max 8 */
#define TXT_SD_ST_UNKNOWN "NOT PROBED" /* max 13 */
#define TXT_SD_ST_NO_CARD "NO CARD" /* max 13 */
#define TXT_SD_ST_MOUNTED "MOUNTED" /* max 13 */
#define TXT_SD_ST_ERROR "ERROR" /* max 13 */
#define TXT_SD_INFO_UNKNOWN "not probed" /* max 35 */
#define TXT_SD_INFO_NO_CARD "no card detected (CMD0 no response)" /* max 35 */
/* file system type (5), two sizes (5 digits each), label (13 with quotes) */
#define TXT_SD_FS_INFO "%s  size %lu MiB  free %lu MiB  label '%s'" /* max 32 */
#define TXT_SD_WORKLOAD "Workload %lu KiB in %u B chunks, dir %s" /* max 43 */
#define TXT_SD_NO_RUN "No test run yet." /* max 58 */
/* test job lines, 58 columns with the numbers */
#define TXT_SD_STOPPED "STOPPED" /* max 13 */
#define TXT_SD_JOB "%s  stage %s  file %s" /* max 17 */
#define TXT_SD_WRITTEN "written %lu B (%.2f s, %.0f KiB/s)" /* max 41 */
#define TXT_SD_READ "read %lu B (%.2f s, %.0f KiB/s)" /* max 41 */
#define TXT_SD_CRC "CRC32 write %08lX read %08lX size %lu" /* max 35 */
#define TXT_SD_FAILED_BYTE "FAILED at %s: byte %lu expected %02X got %02X" /* max 37 */
#define TXT_SD_FAILED_ERR "FAILED at %s: err %d (%s)" /* max 25 */
#define TXT_SD_INTEGRITY "integrity check" /* max 20 */
#define TXT_SD_CANCELLED "Cancelled by operator." /* max 58 */
#define TXT_SD_FOOTER "Remove card only when idle (+UNMOUNT); no hot-plug." /* max 59 */
/* messages, 59 columns with the arguments */
#define TXT_SD_PROBING "Probing card..." /* max 59 */
#define TXT_SD_READING_FREE "Mounted. Reading free space (can take seconds)..." /* max 59 */
#define TXT_SD_FREE_FAILED "free-space query failed: %s" /* max 39 */
#define TXT_SD_MOUNTED_OK "Card mounted." /* max 59 */
#define TXT_SD_BLOCKED "BLOCKED: no card. All other tests remain usable." /* max 59 */
/* the error from app_sd_last_error() follows */
#define TXT_SD_MOUNT_FAILED "Mount failed: %s" /* max 18 */
#define TXT_SD_NO_SPACE "Not enough free space (%lu KiB free)" /* max 52 */
#define TXT_SD_NO_FILE "Cannot create test file in %s: %s" /* max 33 */
#define TXT_SD_RUNNING "Running. CANCEL stops after the current chunk." /* max 59 */
#define TXT_SD_PASS "PASS: data, size and CRC match. File kept until CLEANUP." /* max 59 */
#define TXT_SD_CANCEL_LEFT "Cancelled; partial file %s left for CLEANUP." /* max 42 */
#define TXT_SD_FAIL "FAIL - see stage/error above." /* max 59 */
#define TXT_SD_MOUNT_FIRST "Mount the card first." /* max 59 */
#define TXT_SD_CANCEL_FIRST "Test running: cancel first." /* max 59 */
#define TXT_SD_NOTHING "Nothing to clean (%s missing)." /* max 52 */
#define TXT_SD_CLEANED "Cleanup: deleted %d test file(s), skipped %d (not ours)." /* max 55 */
#define TXT_SD_BUSY "Busy: CANCEL first." /* max 59 */
#define TXT_SD_UNMOUNTED "Unmounted. Safe to remove the card." /* max 59 */
/* results: reasons, 26 columns on the results list (Ukrainian status column) */
#define TXT_SD_R_NO_SPACE "insufficient free space" /* max 26 */
#define TXT_SD_R_MKDIR "stage MKDIR: %s" /* max 11 */
#define TXT_SD_R_KIB "%lu KiB" /* max 21 */
#define TXT_SD_R_PASS "%lu B exact match, CRC %08lX"
#define TXT_SD_R_CANCELLED "cancelled at %s" /* max 16 */
/* a failed stage is at most 9 columns (REMOUNT), the error 2 */
#define TXT_SD_R_FAILED "stage %s err %d" /* max 15 */
/* results: details, two lines */
#define TXT_SD_D_PASS "%s %s w %.0f KiB/s r %.0f KiB/s file %s" /* max 60 */
#define TXT_SD_D_FAILED "file %s; card err: %s" /* max 60 */

/* ------------------------------------------------- core/sdcheck.c */
/* stage of the SD test (sdc_stage_text); sdc_stage_name() stays English */
#define TXT_SD_STAGE_IDLE "IDLE" /* max 10 */
#define TXT_SD_STAGE_OPEN_W "OPEN_W" /* max 10 */
#define TXT_SD_STAGE_WRITE "WRITE" /* max 10 */
#define TXT_SD_STAGE_SYNC "SYNC" /* max 10 */
#define TXT_SD_STAGE_CLOSE_W "CLOSE_W" /* max 10 */
#define TXT_SD_STAGE_REMOUNT "REMOUNT" /* max 10 */
#define TXT_SD_STAGE_OPEN_R "OPEN_R" /* max 10 */
#define TXT_SD_STAGE_SIZE "SIZE" /* max 10 */
#define TXT_SD_STAGE_READ "READ" /* max 10 */
#define TXT_SD_STAGE_CLOSE_R "CLOSE_R" /* max 10 */
#define TXT_SD_STAGE_DONE "DONE" /* max 10 */
#define TXT_SD_STAGE_FAILED "FAILED" /* max 10 */
#define TXT_SD_STAGE_CANCELLED "CANCELLED" /* max 10 */

/* ---------------------------------------------------- hal/sd_spi.h */
/* card error (sd_err_text); sd_err_name() stays English */
#define TXT_SD_ERR_OK "OK" /* max 34 */
#define TXT_SD_ERR_NO_RESPONSE "NO CARD (CMD0 no response)" /* max 34 */
#define TXT_SD_ERR_CMD8 "CMD8 failed" /* max 34 */
#define TXT_SD_ERR_ACMD41 "ACMD41 init timeout" /* max 34 */
#define TXT_SD_ERR_CMD58 "CMD58 OCR failed" /* max 34 */
#define TXT_SD_ERR_CMD16 "CMD16 blocklen failed" /* max 34 */
#define TXT_SD_ERR_CSD "CSD read failed" /* max 34 */
#define TXT_SD_ERR_READ_CMD "read command rejected" /* max 34 */
#define TXT_SD_ERR_READ_TOKEN "read data token timeout" /* max 34 */
#define TXT_SD_ERR_WRITE_CMD "write command rejected" /* max 34 */
#define TXT_SD_ERR_WRITE_REJECT "write data rejected" /* max 34 */
#define TXT_SD_ERR_BUSY "card busy timeout" /* max 34 */
#define TXT_SD_ERR_NOT_INIT "card not initialised" /* max 34 */
#define TXT_SD_ERR_PARAM "bad parameter" /* max 34 */

/* ------------------------------------------------- ui/page_soak.c */
#define TXT_SOAK_TITLE "8 SOAK" /* max 37 */
#define TXT_SOAK_RESULT_TITLE "8 SOAK - result" /* max 37 */
/* duration buttons 100 px wide: 12 columns */
#define TXT_SOAK_1MIN "1 min" /* max 12 */
#define TXT_SOAK_5MIN "5 min" /* max 12 */
#define TXT_SOAK_30MIN "30 min" /* max 12 */
#define TXT_SOAK_60MIN "60 min" /* max 12 */
/* 200 px: 24 columns */
#define TXT_SOAK_START "START SOAK" /* max 24 */
/* 112 px: 13 columns */
#define TXT_SOAK_DONE "DONE" /* max 13 */
/* set-up text from x=10: 58 columns (57 for the duration) */
#define TXT_SOAK_DURATION "Duration: %lu min (task target: 30 min)" /* max 55 */
#define TXT_SOAK_HELP1 "Cycles page renders + animation, ADC sampling, touch," /* max 58 */
#define TXT_SOAK_HELP2 "SD %u KiB write/verify/delete every %u s (if mounted)." /* max 54 */
#define TXT_SOAK_HELP3 "Tap the screen now and then (counted). Tap the bottom" /* max 58 */
#define TXT_SOAK_HELP4 "status bar to STOP. Watchdog catches UI lockups." /* max 58 */
/* status bar while running: 60 columns with the numbers */
#define TXT_SOAK_BAR " SOAK %02lu:%02lu left %02lu:%02lu sd %lu/%lu err %lu drop %lu tch %lu [TAP=STOP]"
#define TXT_SOAK_SCENE "SOAK: partial-update animation" /* max 59 */
/* result: text scale 2 from x=10 */
#define TXT_SOAK_STOPPED "STOPPED (not a complete run)" /* max 29 */
/* result lines, 57 columns with the numbers */
#define TXT_SOAK_ELAPSED "elapsed %lu s, scenes %lu, animation frames %lu" /* max 44 */
#define TXT_SOAK_SD "SD checks ok %lu fail %lu (card errors +%lu)" /* max 49 */
#define TXT_SOAK_ADC "ADC late +%lu dropped +%lu, unknown faults +%lu" /* max 48 */
#define TXT_SOAK_LOOP "main loop max %lu us (GUI responsiveness)" /* max 51 */
#define TXT_SOAK_MEM "heap used %lu B, stack high-water %lu B, bus conflicts %lu" /* max 49 */
#define TXT_SOAK_TOUCHES "touches %lu" /* max 50 */
/* results: reasons, 26 columns on the results list (Ukrainian status column) */
#define TXT_SOAK_R_RUNNING "%lu min" /* max 24 */
#define TXT_SOAK_R_STOPPED "stopped by operator at %lus" /* max 22 */
#define TXT_SOAK_R_ERRORS "errors: sd %lu drop %lu bus %lu" /* max 23 */
#define TXT_SOAK_R_CLEAN "%lu min clean" /* max 24 */
/* results: details, two lines */
#define TXT_SOAK_D "%lus scenes %lu frames %lu sd %lu/%lu adc late %lu drop %lu loopmax %luus heap %luB stack %luB touch %lu" /* max 80 */

/* ------------------------------------------------- ui/touch_input.c */
/* touch calibration state for the screen (tin_cal_state_text); USB and the
 * reports keep tin_cal_state_name(). Splash column: 264 px, 33 columns */
#define TXT_TIN_SAVED "CALIBRATED (saved)" /* max 33 */
#define TXT_TIN_MISSING "NOT CALIBRATED: vendor default" /* max 33 */
#define TXT_TIN_CORRUPT "CAL CORRUPT: vendor default" /* max 33 */
#define TXT_TIN_UNSAVED "CALIBRATED (not saved)" /* max 33 */

/* ------------------------------------------------- ui/page_touch.c */
/* menu buttons 145 px: 17 columns */
#define TXT_TOUCH_BTN_RAW "RAW VIEW" /* max 17 */
#define TXT_TOUCH_BTN_CAL "CALIBRATE (5 pt)" /* max 17 */
#define TXT_TOUCH_BTN_VERIFY "VERIFY 3x3" /* max 17 */
#define TXT_TOUCH_BTN_TRACE "TRACE / DRAG" /* max 17 */
#define TXT_TOUCH_BTN_SAVE "SAVE CAL" /* max 17 */
#define TXT_TOUCH_BTN_ERASE "ERASE SAVED CAL" /* max 17 */
/* buttons 160 px: 19 columns */
#define TXT_TOUCH_BTN_RETRY "RETRY" /* max 19 */
#define TXT_TOUCH_BTN_CANCEL "CANCEL" /* max 19 */
#define TXT_TOUCH_BTN_TO_FLASH "SAVE TO FLASH" /* max 19 */
#define TXT_TOUCH_BTN_NOT_NOW "NOT NOW" /* max 19 */
/* trace header buttons: 80 px, 96 px */
#define TXT_TOUCH_BTN_CLEAR "CLEAR" /* max 9 */
#define TXT_TOUCH_BTN_TRACE_OK "TRACE OK" /* max 11 */
#define TXT_TOUCH_BTN_TRACE_FAIL "TRACE FAIL" /* max 11 */
#define TXT_TOUCH_BTN_VER_AGAIN "VERIFY AGAIN" /* max 21 */
/* 150 px button at text scale 2 */
#define TXT_TOUCH_BTN_KEEP "KEEP" /* max 9 */
/* touch menu; lines at x=10, 460 px: 57 columns */
#define TXT_TOUCH_TITLE "3 TOUCH (XPT2046 resistive)" /* max 37 */
#define TXT_TOUCH_CAL_STATE "Calibration: %s" /* max 57 */
#define TXT_TOUCH_FIT_X "x=%.4f*rx%+.4f*ry%+.1f" /* max 57 */
#define TXT_TOUCH_FIT_Y "y=%.4f*rx%+.4f*ry%+.1f  rot %u  Zthr %u" /* max 57 */
#define TXT_TOUCH_FIT_ERR "fit rms %.1f px, leave-one-out max %.1f px" /* max 57 */
/* test status lines: label, status, reason */
#define TXT_TOUCH_ST_CAL "Calibration: %s  %s" /* max 57 */
#define TXT_TOUCH_ST_VERIFY "Verify 3x3: %s  %s" /* max 57 */
#define TXT_TOUCH_ST_TRACE "Trace: %s  %s" /* max 57 */
#define TXT_TOUCH_RECOVERY "Recovery: hold touch at boot / serial cmd touch-cal" /* max 59 */
#define TXT_TOUCH_NOTHING_TO_SAVE "Nothing to save: no user calibration active." /* max 59 */
#define TXT_TOUCH_SAVED_CAL "Calibration saved to flash." /* max 59 */
#define TXT_TOUCH_SAVE_FAILED "SAVE FAILED" /* max 59 */
#define TXT_TOUCH_ERASED "Saved calibration erased: vendor default active." /* max 59 */
/* calibration targets: text at x=70 (first line x=110) */
#define TXT_TOUCH_CAL_STEP "CALIBRATION  target %d of %d" /* max 46 */
#define TXT_TOUCH_CAL_HOLD1 "Press and hold the centre of the cross" /* max 51 */
#define TXT_TOUCH_CAL_HOLD2 "until it turns green, then release." /* max 51 */
#define TXT_TOUCH_CAL_CANCEL "Hold 5 s anywhere to cancel." /* max 51 */
#define TXT_TOUCH_CAL_RELEASE "Release the screen first." /* max 51 */
#define TXT_TOUCH_CAL_UNSTABLE "Unstable/short press (%d samples): hold longer." /* max 51 */
/* calibration result: header without BACK; lines at x=20, 57 columns */
#define TXT_TOUCH_RESULT_TITLE "3 TOUCH - calibration result" /* max 48 */
#define TXT_TOUCH_REJECTED "REJECTED: %s" /* max 57 */
#define TXT_TOUCH_REJ_SINGULAR "singular fit" /* max 46 */
#define TXT_TOUCH_REJ_SCALE "implausible scale" /* max 46 */
#define TXT_TOUCH_REJ_TAP "inconsistent tap" /* max 46 */
#define TXT_TOUCH_LOO_FAIL "leave-one-out max %.1f px at target %d (limit %.0f)" /* max 57 */
#define TXT_TOUCH_PREV_ACTIVE "Previous calibration is still active." /* max 57 */
#define TXT_TOUCH_FIT_RESULT "Fit rms %.1f px, leave-one-out max %.1f px" /* max 57 */
#define TXT_TOUCH_NEW_ACTIVE "New calibration is ACTIVE (not saved)." /* max 57 */
#define TXT_TOUCH_KEEP_HINT1 "Tap KEEP to confirm it works. Without a tap" /* max 57 */
#define TXT_TOUCH_KEEP_HINT2 "it reverts after %d s." /* max 57 */
#define TXT_TOUCH_REVERTING "reverting in %lu s" /* max 25 */
#define TXT_TOUCH_NOT_CONFIRMED "Calibration not confirmed: previous calibration restored." /* max 59 */
/* save question: header without BACK */
#define TXT_TOUCH_SAVE_TITLE "3 TOUCH - save calibration?" /* max 48 */
#define TXT_TOUCH_SAVE_Q1 "Confirmed. Write to flash now? (explicit save only;" /* max 57 */
#define TXT_TOUCH_SAVE_Q2 "it is loaded automatically after reset)" /* max 57 */
#define TXT_TOUCH_SAVED "Saved to flash." /* max 59 */
/* verification targets: text at x=140, clear of the cross at x=445 */
#define TXT_TOUCH_VER_STEP "VERIFY round %d/%d  target %d/%d" /* max 42 */
#define TXT_TOUCH_VER_TAP "Tap the centre of the cross." /* max 38 */
#define TXT_TOUCH_VER_LAST "last error %.1f px" /* max 38 */
/* verification result: table title, then column labels right-aligned to the
 * numbers (first column starts at x=226) */
#define TXT_TOUCH_VER_TITLE "3 TOUCH - 3x3 verification" /* max 37 */
#define TXT_TOUCH_VER_TABLE "max error per target (px)" /* max 26 */
#define TXT_TOUCH_VER_LEFT "left" /* max 5 */
#define TXT_TOUCH_VER_CENTRE "centre" /* max 8 */
#define TXT_TOUCH_VER_RIGHT "right" /* max 8 */
#define TXT_TOUCH_VER_TOP "top" /* max 26 */
#define TXT_TOUCH_VER_MIDDLE "middle" /* max 26 */
#define TXT_TOUCH_VER_BOTTOM "bottom" /* max 26 */
#define TXT_TOUCH_VER_TAPS "taps %u  within %d px: %u (%.1f%%)" /* max 57 */
#define TXT_TOUCH_VER_MEAN "mean error %.1f px, max %.1f px" /* max 57 */
#define TXT_TOUCH_VER_PASS "PASS (target: >=95% within 12 px)" /* max 57 */
#define TXT_TOUCH_VER_FAIL "FAIL (target: >=95% within 12 px)" /* max 57 */
/* trace: title between BACK and CLEAR (x=94..200); stats line at x=4 */
#define TXT_TOUCH_TRACE_TITLE "TRACE" /* max 13 */
#define TXT_TOUCH_TRACE_STATS "taps %lu | hold %lu ms max %lu | gap %lu ms | %d,%d" /* max 59 */
/* raw view; the two big lines are at text scale 2 */
#define TXT_TOUCH_RAW_TITLE "3 TOUCH - raw view" /* max 37 */
#define TXT_TOUCH_RAW_NOTE "Raw = XPT2046 12-bit (0xD0 'x', 0x90 'y'), Z = 4095+Z1-Z2." /* max 59 */
#define TXT_TOUCH_RAW_XY "raw x %4u  y %4u" /* max 29 */
#define TXT_TOUCH_RAW_Z "Z %4u spread %3u" /* max 29 */
#define TXT_TOUCH_RAW_CONTACT "contact: %s   PENIRQ: %s   threshold Z>%u" /* max 57 */
#define TXT_TOUCH_YES "YES" /* max 3 */
#define TXT_TOUCH_NO "no " /* max 3 */
#define TXT_TOUCH_PENIRQ_LOW "LOW (touch)" /* max 16 */
#define TXT_TOUCH_PENIRQ_HIGH "high" /* max 16 */
#define TXT_TOUCH_RAW_CAL "calibrated x %d  y %d  (%s)" /* max 57 */
#define TXT_TOUCH_RAW_COUNTS "polls %lu  downs %lu  ups %lu" /* max 57 */
/* results: reasons (results list 28 columns; touch menu after the status) */
#define TXT_TOUCH_R_COLLECTING "collecting" /* max 28 */
#define TXT_TOUCH_R_REJECTED "rejected, LOO %.1f px" /* max 34 */
#define TXT_TOUCH_R_CANCELLED "cancelled" /* max 28 */
#define TXT_TOUCH_R_REVERTED "not confirmed -> reverted" /* max 34 */
#define TXT_TOUCH_R_CAL_PASS "rms %.1f, LOO %.1f px" /* max 34 */
#define TXT_TOUCH_R_ABANDONED "abandoned" /* max 28 */
#define TXT_TOUCH_R_VER_RUNNING "in progress" /* max 28 */
#define TXT_TOUCH_R_VER "%.1f%% within %dpx, max %.1fpx" /* max 37 */
#define TXT_TOUCH_R_TRACE "operator; taps %lu, max hold %lu ms" /* max 36 */
/* results: details (two lines on the details page) */
#define TXT_TOUCH_D_VER "n=%u mean=%.1fpx max=%.1fpx cal=%s" /* max 114 */
#define TXT_TOUCH_D_CAL_TAP "5 targets, affine LSQ, confirmed by tap; unsaved" /* max 114 */
#define TXT_TOUCH_D_CAL_SAVE "5 targets, affine LSQ, confirmed; flash save: %s" /* max 114 */

/* ------------------------------------------------- ui/page_keyboard.c */
/* header buttons 124 px: 15 columns; title ends before them (x=230) */
#define TXT_KBD_TITLE "4 KEYBOARD" /* max 17 */
#define TXT_KBD_BTN_MATCH "DISPLAY = REF" /* max 15 */
#define TXT_KBD_BTN_MISMATCH "MISMATCH" /* max 15 */
/* special keys: 56 px keys 6 columns, 64 px 7, SPACE 120 px 14 */
#define TXT_KBD_SHIFT "⇧" /* max 6 */
#define TXT_KBD_SHIFT_ON "⇧ON" /* max 6 */
#define TXT_KBD_LANG_UA "УКР" /* max 7 */
#define TXT_KBD_LANG_LAT "LAT" /* max 7 */
#define TXT_KBD_TO_LETTERS "АБВ" /* max 7 */
#define TXT_KBD_TO_SYMBOLS "?123" /* max 7 */
#define TXT_KBD_SPACE "SPACE" /* max 14 */
#define TXT_KBD_BKSP "⌫" /* max 6 */
#define TXT_KBD_CLEAR "CLR" /* max 6 */
#define TXT_KBD_ENTER "ENTER" /* max 7 */
/* text lines at x=8, 464 px: 58 columns; REF is followed by the 29-letter phrase */
#define TXT_KBD_REF "REF: " /* max 29 */
#define TXT_KBD_COUNTS "%u/%u chars %u/%u bytes %s| bksp %lu lang-sw %lu" /* max 58 */
#define TXT_KBD_LIMIT "LIMIT! " /* max 10 */
#define TXT_KBD_MATCHES "ENTER: MATCHES reference. Confirm at top right." /* max 58 */
#define TXT_KBD_MISMATCH_AT "ENTER: MISMATCH at character %d. Fix and ENTER again." /* max 58 */
#define TXT_KBD_HINT "End-only editing: type at end, ⌫ removes last character." /* max 58 */
#define TXT_KBD_GLYPHS_MISSING "WARNING: font lacks glyphs for some keys" /* max 59 */
#define TXT_KBD_GLYPHS_OK "Glyph coverage: all keys OK" /* max 59 */
#define TXT_KBD_PASS_RECORDED "Keyboard test PASS recorded." /* max 59 */
#define TXT_KBD_FAIL_RECORDED "Keyboard test FAIL recorded." /* max 59 */
/* results: reasons and detail */
#define TXT_KBD_R_MATCH_WAIT "match, awaiting operator" /* max 28 */
#define TXT_KBD_R_INCOMPLETE "incomplete: mismatch at %d" /* max 57 */
#define TXT_KBD_R_DIFFERS "operator: display differs" /* max 57 */
#define TXT_KBD_R_CONFIRMED "match + operator confirmed" /* max 57 */
#define TXT_KBD_R_PROC_INCOMPLETE "procedure incomplete (no correction/switch)" /* max 57 */
#define TXT_KBD_R_NOT_CONFIRMED "match not confirmed" /* max 57 */
#define TXT_KBD_D_STATS "%u cps; backspaces %lu, layout switches %lu, clears %lu" /* max 114 */

/* ------------------------------------------------- core/adkey.c */
/* AD KEY states on the screen; the exports keep adk_state_label() */
#define TXT_ADK_ST_RELEASED "RELEASED" /* max 10 */
#define TXT_ADK_ST_UNKNOWN "UNKNOWN" /* max 10 */
#define TXT_ADK_ST_NONE "NONE" /* max 10 */
/* classifier result on the screen; the exports keep adk_result_name().
 * Also after "ADC0 INVALID: " in the 23-column state line of the live page */
#define TXT_ADK_RES_OK "OK" /* max 12 */
#define TXT_ADK_RES_NOT_DERIVED "NOT_DERIVED" /* max 12 */
#define TXT_ADK_RES_MISSING "MISSING_CAPTURES" /* max 12 */
#define TXT_ADK_RES_FEW_SAMPLES "TOO_FEW_SAMPLES" /* max 12 */
#define TXT_ADK_RES_OVERLAP "OVERLAP" /* max 12 */
#define TXT_ADK_RES_GAP "GAP_TOO_SMALL" /* max 12 */
/* supply button of the setup page, 472 px; the exports keep adk_supply_name() */
#define TXT_ADK_SUP_J14 "VCC=CrowPanel 3V3 (J2.16), board on USB-C J14" /* max 58 */
#define TXT_ADK_SUP_J15 "VCC=CrowPanel 3V3 (J2.16), board on USB-C J15" /* max 58 */
#define TXT_ADK_SUP_OTHER "VCC=CrowPanel 3V3 (J2.16), other approved supply" /* max 58 */

/* ----------------------------------------------- ui/page_adkey.c */
/* calibration state for the screen (adk_rt_cal_state_text): live page at
 * x=286, 190 px = 23 columns; splash 33, status page 50 */
#define TXT_ADK_CAL_VALID "ADC%u VALID (%s)" /* max 12 */
#define TXT_ADK_CAL_SAVED "saved" /* max 12 */
#define TXT_ADK_CAL_NOT_SAVED "NOT saved" /* max 12 */
#define TXT_ADK_CAL_INVALID "ADC%u INVALID: %s" /* max 13 */
#define TXT_ADK_CAL_NONE "ADC%u NOT CALIBRATED" /* max 22 */
#define TXT_ADK_CAL_LOST "ADC%u saved cal %s" /* max 10 */
/* flash slot state (persist_status_name() stays English for USB) */
#define TXT_ADK_PS_OK "OK" /* max 14 */
#define TXT_ADK_PS_EMPTY "EMPTY" /* max 14 */
#define TXT_ADK_PS_CORRUPT "CORRUPT" /* max 12 */
#define TXT_ADK_PS_VERSION "WRONG VERSION" /* max 12 */
#define TXT_ADK_PS_WRITE "WRITE FAILED" /* max 14 */
#define TXT_ADK_PS_VERIFY "VERIFY FAILED" /* max 14 */
/* page header: names, the same in every language */
#define TXT_ADK_HEADER "7 AD KEY GP%u/ADC%u %s" /* max 19 */
/* header after "7 AD KEY GP26/ADC0 " (x=246), clear of the clock at x=396 */
#define TXT_ADK_H_LIVE "live" /* max 18 */
#define TXT_ADK_H_CAPTURE "capture" /* max 18 */
#define TXT_ADK_H_COMPARE "compare" /* max 18 */
#define TXT_ADK_H_REVIEW "review" /* max 18 */
#define TXT_ADK_H_CLASSIFIER "classifier" /* max 18 */
#define TXT_ADK_H_CCODE "C config" /* max 18 */
#define TXT_ADK_H_VALIDATION "validation" /* max 18 */
#define TXT_ADK_H_VRESULT "validation result" /* max 18 */
#define TXT_ADK_H_INTERF "interference" /* max 18 */
#define TXT_ADK_H_IF_RESULT "interference result" /* max 19 */
#define TXT_ADK_H_CMP_RESULT "compare vs saved" /* max 18 */
#define TXT_ADK_H_SETUP "setup" /* max 18 */
#define TXT_ADK_H_MORE "more" /* max 18 */
/* live page; chart scale right of the chart: 70 px */
#define TXT_ADK_CHART_2S "2 s" /* max 8 */
/* buttons 116 px: 14 columns, the last one 112 px: 13 */
#define TXT_ADK_BTN_CALIBRATE "CALIBRATE" /* max 14 */
#define TXT_ADK_BTN_VALIDATE "VALIDATE" /* max 14 */
#define TXT_ADK_BTN_SETUP "SETUP" /* max 14 */
#define TXT_ADK_BTN_MORE "MORE..." /* max 13 */
/* measurement lines, 472 px: 59 columns including the numbers */
#define TXT_ADK_LIVE_RAW "raw %4u filt %4u  ~%.3f V est. (Vref %u mV %s)" /* max 35 */
#define TXT_ADK_VREF_MEAS "meas." /* max 7 */
#define TXT_ADK_VREF_NOM "nominal" /* max 7 */
#define TXT_ADK_LIVE_STATS "1 s raw: min %u max %u mean %.1f sd %.2f (n=%lu)" /* max 38 */
/* key at text scale 2, 276 px */
#define TXT_ADK_NOT_CAL "NOT CALIBRATED" /* max 17 */
/* x=286, 190 px */
#define TXT_ADK_LIVE_HYST "hyst %u db %u ms" /* max 19 */
#define TXT_ADK_LIVE_EVENTS "events P%lu R%lu rep%lu unk%lu | last: %s" /* max 27 */
#define TXT_ADK_LIVE_ADC "12-bit %luHz med-%u n=%lu late %lu miss %lu drop %lu" /* max 41 */
/* warnings, one line of 59 columns together */
#define TXT_ADK_W_CLIP "CLIPPING(rail)" /* max 14 */
#define TXT_ADK_W_NOISY "NOISY" /* max 5 */
#define TXT_ADK_W_CAL "CAL INVALID/OVERLAP" /* max 19 */
#define TXT_ADK_W_MISSED "MISSED SAMPLES" /* max 14 */
#define TXT_ADK_W_LOG_FULL "LOG FULL" /* max 13 */
#define TXT_ADK_LIVE_NO_WARN "no warnings (a floating input can still look plausible)" /* max 59 */
#define TXT_ADK_LIVE_LOG "log %lu/%u%s dropped %lu" /* max 30 */
#define TXT_ADK_LIVE_REC " LIVE-REC" /* max 9 */
/* last event, after "last: " on the live page and the validation page */
#define TXT_ADK_EV_PRESS "PRESS %s (%lu ms)" /* max 16 */
#define TXT_ADK_EV_RELEASE "RELEASE %s" /* max 12 */
#define TXT_ADK_EV_UNKNOWN "UNKNOWN > %u ms" /* max 16 */
/* capture prompt: from x=10, 58 columns including the numbers */
#define TXT_ADK_CAP_STATE "State %u of 6, capture %u of %d" /* max 50 */
#define TXT_ADK_CAP_HANDS_OFF "Do NOT touch the module. Tap START." /* max 58 */
#define TXT_ADK_CAP_HOLD "Press and HOLD only button slot %u (%s)," /* max 48 */
#define TXT_ADK_CAP_THEN "then tap START. Keep holding until DONE appears." /* max 58 */
#define TXT_ADK_CAP_RELEASE "Release between captures (independent presses)." /* max 58 */
#define TXT_ADK_CAP_SETTLE "settle %d ms excluded, then %d samples at %d Hz" /* max 49 */
#define TXT_ADK_CAP_PROGRESS "%s  %u/%d  raw %u" /* max 30 */
#define TXT_ADK_SETTLING "settling" /* max 12 */
/* also the result reason while capturing */
#define TXT_ADK_CAPTURING "capturing" /* max 12 */
/* buttons: START 170 px (21 columns), ABORT 150 or 170 px (18) */
#define TXT_ADK_BTN_START "START" /* max 20 */
#define TXT_ADK_BTN_ABORT "ABORT" /* max 18 */
/* capture review, from x=10: 58 columns */
#define TXT_ADK_REV_SAMPLES "samples %lu   clipping %lu" /* max 48 */
#define TXT_ADK_REV_MINMAX "min %u   max %u   range %u" /* max 44 */
#define TXT_ADK_REV_MEAN "mean %.1f   median %.1f   sd %.2f" /* max 40 */
#define TXT_ADK_REV_PCT "p01 %u   p99 %u" /* max 48 */
#define TXT_ADK_REV_NOISY "WARNING: noisy / unstable (did the press change?)" /* max 58 */
#define TXT_ADK_REV_RAIL "NOTE: samples at a rail (valid for a key to GND/VCC)" /* max 58 */
#define TXT_ADK_REV_SAVED "saved: center %.1f sd %.2f window %u..%u" /* max 40 */
/* buttons 150 px: 18 columns */
#define TXT_ADK_BTN_ACCEPT "ACCEPT" /* max 18 */
#define TXT_ADK_BTN_RETRY "RETRY" /* max 18 */
/* result reasons and details (results page: list 28 columns, details 57) */
#define TXT_ADK_R_DERIVED "derived, %u captures/state, not saved" /* max 56 */
#define TXT_ADK_R_CAL_DETAIL "GP%u ADC%u hyst %u db %u ms vref %u mV %s, supply id %u" /* max 90 */
#define TXT_ADK_MEASURED "measured" /* max 12 */
#define TXT_ADK_NOMINAL "nominal" /* max 12 */
#define TXT_ADK_R_SAVED "derived+saved, CRC %08lX" /* max 20 */
#define TXT_ADK_R_VALID "rec %lu/%u wrong %lu miss %lu extra %u" /* max 50 */
#define TXT_ADK_R_VALID_DETAIL "unknown faults %u; released-period extra %u; debounce %u ms" /* max 100 */
#define TXT_ADK_R_BASELINE "baseline" /* max 28 */
#define TXT_ADK_R_LOAD "load" /* max 28 */
#define TXT_ADK_R_NO_EFFECT_SD "no effect (redraw+SD)" /* max 28 */
#define TXT_ADK_R_NO_EFFECT "no effect (redraw only)" /* max 28 */
#define TXT_ADK_R_IF_FAIL "events or values left RELEASED window" /* max 57 */
#define TXT_ADK_R_CMP_PASS "all states within saved windows" /* max 57 */
#define TXT_ADK_R_CMP_FAIL "distribution moved" /* max 28 */
#define TXT_ADK_R_ABORTED "aborted" /* max 28 */
#define TXT_ADK_R_NO_VALID_CAL "no valid calibration" /* max 28 */
#define TXT_ADK_R_NO_SAVED_CAL "no saved calibration" /* max 30 */
#define TXT_ADK_R_PROMPTS "prompts" /* max 28 */
/* classifier page, 468 px: 58 columns */
#define TXT_ADK_DER_VALID "VALID %s" /* max 46 */
#define TXT_ADK_DER_INVALID2 "INVALID: %s  states %s/%s" /* max 26 */
#define TXT_ADK_DER_INVALID1 "INVALID: %s  states %s" /* max 26 */
/* column heads over "%-8s %7.1f %5.1f %5u-%-5u %5u-%-5u": keep the columns */
#define TXT_ADK_DER_HEAD "label     center    sd   observed     accept  (asc.)" /* max 58 */
/* RELEASED in an 8-column table column */
#define TXT_ADK_ST_RELEASED_COL "RELEASED" /* max 8 */
#define TXT_ADK_DER_BOUNDS "boundaries %u %u %u %u %u" /* max 34 */
#define TXT_ADK_DER_PARAMS "hyst %u codes, debounce %u ms, UNKNOWN timeout %u ms" /* max 51 */
#define TXT_ADK_DER_GAPS "Gaps between windows are UNKNOWN (guard) regions." /* max 58 */
#define TXT_ADK_DER_CHORDS "Chords are unsupported (module reports min-value key)." /* max 58 */
#define TXT_ADK_DER_NOT_FORCED "Not forced: samples stay UNKNOWN. Redo captures," /* max 58 */
#define TXT_ADK_DER_WIRING "check wiring/supply (3.3 V only, never 5 V into GP26)." /* max 58 */
#define TXT_ADK_DER_SAVED "saved in flash" /* max 58 */
#define TXT_ADK_DER_NOT_SAVED "not saved (explicit SAVE required)" /* max 58 */
/* buttons 116 px: 14 columns, the last one 112 px: 13 */
#define TXT_ADK_BTN_SAVE "SAVE TO FLASH" /* max 14 */
#define TXT_ADK_BTN_CCODE "C CONFIG" /* max 14 */
#define TXT_ADK_BTN_REDO "REDO" /* max 14 */
#define TXT_ADK_BTN_DONE "DONE" /* max 13 */
/* C config page: under the code, left of DONE (x=4, 352 px) */
#define TXT_ADK_CCODE_HINT "(tap text to scroll)" /* max 44 */
/* validation, from x=10, 460 px: 57 columns including the numbers */
#define TXT_ADK_VAL_PROMPT "prompt %u of %u  (%u presses per key, shuffled)" /* max 49 */
/* text scale 3, 460 px: 19 columns with the key label (up to 6) */
#define TXT_ADK_VAL_PRESS "PRESS" /* max 12 */
#define TXT_ADK_VAL_RELEASE "RELEASE" /* max 12 */
#define TXT_ADK_VAL_TIMEOUT "timeout in %lu s -> counted as MISS" /* max 54 */
#define TXT_ADK_VAL_ALL_DONE "all %u prompts done" /* max 54 */
/* text scale 3, 460 px */
#define TXT_ADK_VAL_HANDS_OFF "HANDS OFF %2lu s" /* max 17 */
#define TXT_ADK_VAL_EXTRA_NOTE "Any event now counts as an EXTRA event." /* max 57 */
#define TXT_ADK_VAL_COUNTS "recognised %lu  wrong %lu  missed %lu  extra %u  unk %u" /* max 50 */
#define TXT_ADK_VAL_LAST "last: %s" /* max 30 */
/* button 170 px: 21 columns */
#define TXT_ADK_BTN_SKIP "SKIP (MISS)" /* max 20 */
/* validation result, 470 px: 58 columns. Column heads over
 * "%-8s %4u%4u%4u%4u%4u%5u | %2u/%-2u %3u  %3lu/%-3lu": keep the columns */
#define TXT_ADK_VR_HEAD "true\\pred  K1  K2  K3  K4  K5 MISS | ok/n wrong lat ms" /* max 58 */
#define TXT_ADK_VR_EXTRA "extra events %u (during %us hands-off: %u), unknown %u" /* max 52 */
#define TXT_ADK_VR_PASS "PASS: all recognised, 0 wrong, 0 extra events" /* max 58 */
#define TXT_ADK_VR_FAIL "FAIL (target: 20/20 each, 0 wrong, 0 extra)" /* max 58 */
#define TXT_ADK_VR_LAT "lat = first departing sample -> debounced event" /* max 58 */
/* interference, from x=10: 58 columns */
#define TXT_ADK_IF_HANDS_OFF "Keep hands OFF the AD KEY module (RELEASED)." /* max 58 */
#define TXT_ADK_IF_PLAN "10 s baseline, then 10 s with continuous redraw" /* max 56 */
#define TXT_ADK_IF_AND "and %s." /* max 8 */
#define TXT_ADK_IF_SD_LOAD "SD write/verify cycles" /* max 50 */
#define TXT_ADK_IF_NO_SD "NO SD load (card not mounted)" /* max 50 */
/* text scale 2, 300 px: 18 columns with the seconds */
#define TXT_ADK_IF_BASELINE "BASELINE %2lu s" /* max 16 */
#define TXT_ADK_IF_LOAD "LOAD %2lu s" /* max 16 */
/* result, 460 px: 57 columns including the numbers */
#define TXT_ADK_IF_BASE_LINE "baseline: %u..%u mean %.1f sd %.2f, events %lu" /* max 35 */
#define TXT_ADK_IF_LOAD_LINE "load    : %u..%u mean %.1f sd %.2f, events %lu" /* max 35 */
#define TXT_ADK_IF_FRAMES "redraw frames %lu, SD cycles ok %lu fail %lu%s" /* max 37 */
#define TXT_ADK_IF_NO_CARD " (no card)" /* max 13 */
#define TXT_ADK_IF_WINDOW "RELEASED window %u..%u (calibration %s)" /* max 37 */
#define TXT_ADK_IF_CAL_VALID "valid" /* max 9 */
#define TXT_ADK_IF_CAL_INVALID "INVALID" /* max 9 */
/* summary on the MORE page (two lines of 57 columns after "Interference: ")
 * and in the result details; the report keeps the English one */
#define TXT_ADK_IF_SUMMARY "base %u-%u m%.1f sd%.2f | load %u-%u m%.1f sd%.2f | ev %lu/%lu sd %lu ok %lu fail" /* max 56 */
#define TXT_ADK_IF_NOT_RUN "not run" /* max 40 */
/* compare result, 470 px: 58 columns. Column heads over
 * "%-8s %6.1f %4.1f %4u-%-4u %6.1f %4.1f %4u-%-4u %s": keep the columns */
#define TXT_ADK_CMP_HEAD "state     saved   sd window      new   sd min-max   ok" /* max 58 */
#define TXT_ADK_CMP_YES "yes" /* max 3 */
#define TXT_ADK_CMP_NO "NO" /* max 3 */
#define TXT_ADK_CMP_PASS "PASS: every new capture lies inside its saved window" /* max 58 */
#define TXT_ADK_CMP_FAIL "FAIL: drift/new distribution outside saved window" /* max 58 */
/* setup page, from x=6: 59 columns */
#define TXT_ADK_SET_LABELS "Physical label per button slot (tap to cycle):" /* max 59 */
#define TXT_ADK_SET_SUPPLY "Supply condition (recorded in calibration):" /* max 59 */
#define TXT_ADK_SET_VREF "ADC reference: enter measured 3V3 (meter) if available:" /* max 59 */
/* value fields 80 and 60 px */
#define TXT_ADK_SET_MV "%u mV" /* max 6 */
#define TXT_ADK_SET_MS "%u ms" /* max 4 */
/* button 236 px: 29 columns */
#define TXT_ADK_SET_VMEAS "Vref: MEASURED" /* max 29 */
#define TXT_ADK_SET_VNOM "Vref: NOMINAL" /* max 29 */
/* captures label at x=6 up to the debounce label at x=174 */
#define TXT_ADK_SET_CAPS "Captures/state" /* max 20 */
#define TXT_ADK_SET_DEBOUNCE "Debounce" /* max 37 */
/* MORE page buttons 225 px: 27 columns */
#define TXT_ADK_BTN_INTERF "INTERFERENCE TEST" /* max 27 */
#define TXT_ADK_BTN_COMPARE "COMPARE VS SAVED" /* max 27 */
#define TXT_ADK_BTN_ERASE "ERASE SAVED CAL" /* max 27 */
#define TXT_ADK_BTN_CLRLOG "CLEAR SAMPLE LOG" /* max 27 */
#define TXT_ADK_BTN_LOGLIVE "LIVE LOGGING ON/OFF" /* max 27 */
#define TXT_ADK_BTN_CHANNEL "CHANNEL ADC0/ADC1" /* max 27 */
/* MORE page lines, from x=10: 57 columns */
#define TXT_ADK_MORE_IF "Interference: %s" /* max 14 */
#define TXT_ADK_MORE_LOG "Sample log %lu/%u entries, %s" /* max 26 */
#define TXT_ADK_MORE_LIVE_ON "live logging ON" /* max 21 */
#define TXT_ADK_MORE_LIVE_OFF "live logging off" /* max 21 */
/* messages: the footer line of the MORE page, a free line of the live page
 * (472 px: 59 columns) or the "saved" line of the classifier page (58) */
#define TXT_ADK_F_VAL_NEEDS_CAL "Validation needs a VALID calibration first." /* max 59 */
#define TXT_ADK_F_INVALID_NOT_SAVED "Invalid calibration is not saved." /* max 58 */
#define TXT_ADK_F_SAVED "Saved to flash." /* max 58 */
#define TXT_ADK_F_IF_NEEDS_CAL "Interference test needs a VALID calibration." /* max 59 */
#define TXT_ADK_F_CMP_NEEDS_CAL "Needs a VALID calibration saved in flash (then reset)." /* max 59 */
#define TXT_ADK_F_ERASED "Saved calibration erased (RAM copy kept until reset)." /* max 59 */
#define TXT_ADK_F_LOG_CLEARED "Sample log cleared." /* max 59 */
#define TXT_ADK_F_LIVE_ON "Live logging ON (fills RAM log)." /* max 59 */
#define TXT_ADK_F_LIVE_OFF "Live logging off." /* max 59 */
#define TXT_ADK_F_CH1_OFF "ADC1/GP27 disabled (CFG_ADKEY2_ENABLED=0)." /* max 59 */
#define TXT_ADK_F_ACTIVE1 "Active: ADC1/GP27" /* max 59 */
#define TXT_ADK_F_ACTIVE0 "Active: ADC0/GP26" /* max 59 */

/* ---- ui/page_game.c (main firmware: ui/page_signal_run.c, same keys) */
/* name of the game: scale 3 on the title, 324 px before the mascot; also the
 * header of the main firmware and its games menu */
#define TXT_GAME_NAME "SIGNAL RUN" /* max 13 */
/* diagnostic firmware header: 94..240, the HUD is right of it */
#define TXT_GAME_HEADER "6 GAME: SIGNAL RUN" /* max 18 */
/* header, right-aligned at x = 468, at most 28 columns: score, high score,
 * stage, lives (15 columns of numbers) */
#define TXT_GAME_HUD "SC %06lu HI %06lu S%d L%d" /* max 13 */
/* overlay 300 px wide: line 1 at scale 2 (18 letters), line 2 37 columns;
 * %s is an AD KEY label (up to 6 letters) */
#define TXT_GAME_PAUSED "PAUSED" /* max 18 */
#define TXT_GAME_PAUSED_HINT "%s resumes, BACK quits" /* max 31 */
#define TXT_GAME_STAGE_CLEAR "STAGE %d CLEAR" /* max 16 */
#define TXT_GAME_RELAY "relay reached  +%d" /* max 32 */
#define TXT_GAME_OVER "GAME OVER" /* max 18 */
#define TXT_GAME_OVER_HINT "score %06lu - press any AD key" /* max 31 */
/* title buttons: 150 px (18 columns), 124 px (15), 174 px (21) */
#define TXT_GAME_AUTOFIRE_ON "AUTO-FIRE: ON" /* max 18 */
#define TXT_GAME_AUTOFIRE_OFF "AUTO-FIRE: OFF" /* max 18 */
#define TXT_GAME_SOUND_ON "SOUND: ON" /* max 15 */
#define TXT_GAME_SOUND_OFF "SOUND: OFF" /* max 15 */
#define TXT_GAME_KEY_SETUP "KEY SETUP" /* max 21 */
#define TXT_GAME_OPEN_ADKEY "OPEN 7 AD KEY" /* max 21 */
/* title text: 300 px fields (37 columns); the description ends before the
 * mascot at x = 340 (38 columns) */
#define TXT_GAME_PRESS_START "Press any AD key to start" /* max 37 */
#define TXT_GAME_UNCAL1 "AD KEY not calibrated: open" /* max 37 */
#define TXT_GAME_UNCAL2 "7 AD KEY and calibrate first." /* max 37 */
#define TXT_GAME_ABOUT1 "Fly the courier drone through" /* max 38 */
#define TXT_GAME_ABOUT2 "the caverns to the relay mast." /* max 38 */
#define TXT_GAME_ABOUT3 "Shoot drones, bomb jammers," /* max 38 */
#define TXT_GAME_ABOUT4 "dodge the rockets." /* max 38 */
#define TXT_GAME_HISCORE "HI-SCORE %06lu" /* max 33 */
/* one-shot note after SAVE: 448 px (56 columns); %s is persist_status_text() */
#define TXT_GAME_KEYS_SAVED "Keys saved." /* max 56 */
#define TXT_GAME_KEYS_NOT_SAVED "Keys NOT saved (%s): until reboot" /* max 42 */
/* game functions (the console keeps gk_func_name()): 72 px in the setup rows */
#define TXT_GAME_F_UP "UP" /* max 9 */
#define TXT_GAME_F_DOWN "DOWN" /* max 9 */
#define TXT_GAME_F_FIRE "FIRE" /* max 9 */
#define TXT_GAME_F_BOMB "BOMB" /* max 9 */
#define TXT_GAME_F_PAUSE "PAUSE" /* max 9 */
/* key setup: title at scale 2 before the subtitle at x = 180 */
#define TXT_GAME_SU_TITLE "KEY SETUP" /* max 9 */
#define TXT_GAME_SU_SUBTITLE "function -> AD key" /* max 37 */
/* bottom buttons 114 px (14 columns), CHANGE 142 px (17) */
#define TXT_GAME_SU_ALL "ASSIGN ALL" /* max 14 */
#define TXT_GAME_SU_DEFAULTS "DEFAULTS" /* max 14 */
#define TXT_GAME_CANCEL "CANCEL" /* max 14 */
#define TXT_GAME_SAVE "SAVE" /* max 14 */
#define TXT_GAME_SU_CHANGE "CHANGE" /* max 17 */
/* a row: 220 px while waiting; after a key label (up to 6 letters at scale 2)
 * the number has 14 columns before the CHANGE button */
#define TXT_GAME_SU_WAIT "press an AD key..." /* max 27 */
#define TXT_GAME_SU_KEYNO "key #%u" /* max 13 */
#define TXT_GAME_SU_KEYNO_OLD "key #%u (old)" /* max 13 */
/* message line: 464 px (58 columns); function names up to 7 letters, AD KEY
 * labels up to 6 */
#define TXT_GAME_SU_HELP "ASSIGN ALL, or CHANGE one. Pressing a key shows its job." /* max 58 */
#define TXT_GAME_SU_PROMPT "Press the AD key for %s%s" /* max 44 */
#define TXT_GAME_SU_TAKEN "%s is already %s - press another key" /* max 45 */
#define TXT_GAME_SU_DONE "All 5 assigned. SAVE to keep, CANCEL to discard." /* max 58 */
#define TXT_GAME_SU_MOVED "%s = %s; %s moved to %s" /* max 32 */
#define TXT_GAME_SU_KEYINFO "%s (key #%u) = %s" /* max 43 */
/* followed by the five functions and keys: 46 columns with K1..K5 */
#define TXT_GAME_SU_DEFAULTS_MSG "Defaults:" /* max 12 */
#define TXT_GAME_SU_FINISH "Finish ASSIGN ALL first (or CANCEL)." /* max 58 */
#endif
