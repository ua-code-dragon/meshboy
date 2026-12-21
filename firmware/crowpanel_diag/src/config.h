/*
 * Compile-time configuration. All thresholds here are ENGINEERING DEFAULTS
 * proposed for this project (task T01), not manufacturer guarantees.
 */
#ifndef CONFIG_H
#define CONFIG_H

#define FW_NAME               "MESHBOY-DIAG"
#define FW_VERSION            "0.1.0"

/* ---- SPI clocks (requested; actual value is reported on the Status page) */
#define CFG_LCD_SPI_HZ        62500000u  /* vendor TFT_eSPI asked 80 MHz -> clk_peri/2 */
#define CFG_TOUCH_SPI_HZ      2000000u   /* XPT2046 DCLK, vendor used 2.5 MHz */
#define CFG_SD_INIT_HZ        400000u    /* SD spec: <= 400 kHz during identification */
#define CFG_SD_FAST_HZ        12500000u  /* conservative on a 3-device shared bus */

/* ---- Touch (XPT2046) ---------------------------------------------------- */
#define CFG_TOUCH_Z_THRESHOLD     350   /* TFT_eSPI Z_THRESHOLD default; raw page shows Z */
#define CFG_TOUCH_RAW_SPREAD_MAX  40    /* max raw spread between position samples */
#define CFG_TOUCH_POLL_MS         10
#define CFG_TOUCH_PRESS_SAMPLES   2     /* consecutive valid polls before DOWN */
#define CFG_TOUCH_RELEASE_SAMPLES 3     /* consecutive empty polls before UP  */
#define CFG_TOUCH_VERIFY_TOL_PX   12    /* project target: 95% of taps within 12 px */
#define CFG_TOUCH_VERIFY_ROUNDS   2     /* 3x3 grid repeated N times */
#define CFG_TOUCH_CAL_MAX_RESID_PX 25.0f /* reject calibration if any target worse */
#define CFG_TOUCH_CAL_CONFIRM_S   15    /* revert new calibration if not confirmed */
#define CFG_RECOVERY_WINDOW_MS    3000  /* boot: hold touch anywhere -> recalibrate */
#define CFG_RECOVERY_HOLD_MS      1500

/* ---- Splash / screensaver (art: assets/, tools/gen_image.py) ------------- */
#define CFG_SPLASH_SCANLINE_PCT   30    /* darken odd rows of the splash art */
#define CFG_SAVER_IDLE_S          120   /* idle time on the main menu; 0 = never */
#define CFG_SAVER_BL_PCT          20    /* backlight while the saver runs */
#define CFG_SAVER_FRAME_MS        50    /* mascot moves CFG_SAVER_STEP_PX per frame */
#define CFG_SAVER_STEP_PX         1

/* ---- Keyboard ------------------------------------------------------------ */
#define CFG_KBD_MAX_CPS        64       /* bounded input: code points */
#define CFG_KBD_MAX_BYTES      192      /* bounded input: UTF-8 bytes */
#define CFG_KBD_REFERENCE      "\xD2\x90\xD2\x91 \xD0\x84\xD1\x94 \xD0\x86\xD1\x96 \xD0\x87\xD1\x97 \xD0\xB7'\xD1\x97\xD0\xB2 Meshboy-42?"
/*  = "Ґґ Єє Іі Її з'їв Meshboy-42?" (escaped so the source stays ASCII-safe) */

/* ---- SD test ------------------------------------------------------------- */
#define CFG_SD_DIR             "/PBDIAG"
#define CFG_SD_DEFAULT_KIB     256
#define CFG_SD_CHUNK           4096     /* bytes per step: never buffers the file */
#define CFG_SD_MIN_FREE_MARGIN_KIB 64

/* ---- AD KEY acquisition --------------------------------------------------- */
#define CFG_ADK_RATE_HZ        200
#define CFG_ADK_FILTER_WIN     5        /* running median window (odd) */
#define CFG_ADK_SETTLE_MS      250
#define CFG_ADK_CAPTURE_SAMPLES 400
#define CFG_ADK_CAPTURES_PER_STATE 3
#define CFG_ADK_DEBOUNCE_MS    30
#define CFG_ADK_HYST_CODES     16       /* upper bound; derivation may reduce it */
#define CFG_ADK_UNKNOWN_TIMEOUT_MS 250
#define CFG_ADK_MIN_GAP_CODES  24
#define CFG_ADK_GAP_SIGMA_K    3.0f
#define CFG_ADK_REPEAT_DELAY_MS 500
#define CFG_ADK_REPEAT_MS      150
#define CFG_ADK_VALID_PRESSES  20
#define CFG_ADK_VALID_RELEASED_S 30
#define CFG_ADK_PROMPT_TIMEOUT_S 10
#define CFG_ADK_NOISE_WARN_STD 20.0f    /* codes */
#define CFG_ADK_CLIP_LO        2
#define CFG_ADK_CLIP_HI        4093
#define CFG_ADK_LOG_ENTRIES    8192     /* RAM sample log (12 B each) for capture-then-export */
#define CFG_ADC_VREF_NOMINAL_MV 3300    /* ADC_AVDD = +3V3 rail via R5 0R [SCH]; NOT measured */

/* Second AD KEY module on GP27/ADC1: disabled until wiring is confirmed. */
#define CFG_ADKEY2_ENABLED     0

/* ---- Optional digital buttons -------------------------------------------- */
/* Empty by default: the page reports BLOCKED. To enable, list pins from the
 * audited candidates {2,3,6,7,19}, e.g.:
 *   #define CFG_DIGITAL_BUTTONS {2, 3}
 *   #define CFG_DIGITAL_BUTTON_COUNT 2
 * Buttons are assumed active-low to GND with the internal pull-up enabled. */
#define CFG_DIGITAL_BUTTON_COUNT 0
#define CFG_DIGITAL_BUTTONS    {0}
#define CFG_DBTN_DEBOUNCE_MS   25
#define CFG_DBTN_REPEAT_DELAY_MS 500
#define CFG_DBTN_REPEAT_MS     150
#define CFG_DBTN_TARGET_PRESSES 50

/* ---- Soak ------------------------------------------------------------------ */
#define CFG_SOAK_DEFAULT_MIN   30
#define CFG_SOAK_SD_PERIOD_S   60
#define CFG_SOAK_SD_KIB        16
#define CFG_WATCHDOG_MS        5000

/* ---- Diagnostics UART (CH340 on USB-C J15) ------------------------------- */
#define CFG_DIAG_UART_BAUD     115200

#endif
