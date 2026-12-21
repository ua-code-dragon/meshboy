/*
 * CrowPanel Pico HMI 3.5" (DIS01135P) board definition.
 *
 * EVIDENCE (inspected 2026-11-24, see docs/PIN_OWNERSHIP.md for the full matrix):
 *   [SCH] Eagle schematic "CrowPanel Pico Display-3.5_V1.0-240412.sch"
 *         (repo Elecrow-RD/CrowPanel-Pico-Display-3.5-inch-480320 @ d6c529b6),
 *         netlist extracted from the XML; PDF "..._V1.0-SCH.pdf" text cross-checked.
 *   [VEN] Vendor TFT_eSPI 2.5.43 User_Setup.h (ILI9488_DRIVER, pins) and the
 *         factory firmware source factory_sourcecode/PICO_3.5/PICO_3.5.ino.
 *   [LCD] LCD_352326_Specification.pdf: "Driver IC ILI9488", 320xRGBx480.
 *
 * Nothing in this file is guessed: every pin below is present in [SCH]; the
 * pins used by the vendor demo also match [VEN].
 */
#ifndef BOARD_H
#define BOARD_H

/* ---- Shared SPI bus: SPI1 (LCD + touch + microSD) [SCH][VEN] ---------- */
#define BOARD_SPI_INST        spi1
#define PIN_SPI_SCK           10   /* LCD WR(SCL), XPT2046 DCLK, SD SCLK; 1K pull-up R25 */
#define PIN_SPI_MOSI          11   /* LCD SDA, XPT2046 DIN, SD DI; 1K pull-up R24      */
#define PIN_SPI_MISO          12   /* XPT2046 DOUT, SD DO; 10K pull-up R40.
                                      LCD SDO is NOT connected [SCH].                  */
/* ---- ILI9488 LCD (4-line SPI: IM2..0 strapped 1,1,1 by R15/R17/R21) ---- */
#define PIN_LCD_CS            9    /* [SCH] GP9/LCD_CS, [VEN] TFT_CS 9      */
#define PIN_LCD_DC            8    /* [SCH] GP8/LCD_DC -> RS, [VEN] TFT_DC 8 */
#define PIN_LCD_RST           15   /* [SCH] GP15/LCD_RST, [VEN] TFT_RST 15   */
#define PIN_LCD_BL            18   /* [SCH] GP18/LCD_BL_PWM -> Q1 gate (low-side
                                      switch of LED-K); [VEN] LCD_BL HIGH = on.
                                      GP13 net "LCD_BL" has no connection.  */
#define LCD_NATIVE_W          320
#define LCD_NATIVE_H          480
#define LCD_W                 480  /* landscape, vendor setRotation(1) */
#define LCD_H                 320

/* ---- XPT2046 resistive touch controller (U3) ---------------------------- */
#define PIN_TOUCH_CS          16   /* [SCH] GP16/TP_CS, [VEN] TOUCH_CS 16 */
#define PIN_TOUCH_IRQ         17   /* [SCH] GP17/TP_IRQ -> PENIRQ, 10K pull-up R105 */

/* ---- microSD (SD1, SPI mode) ------------------------------------------- */
#define PIN_SD_CS             22   /* [SCH] GP22/SD_CS, 10K pull-up R36; [VEN] _CS 22.
                                      Card-detect contact is NOT wired [SCH].     */

/* ---- Buzzer (B1 BEEP_5025, low-side N-MOSFET Q2) ------------------------ */
#define PIN_BUZZER            14   /* [SCH] GP14/BUZZER -> Q2 gate; [VEN] tone(14, 2700) */
#define BUZZER_FREQ_HZ        2700 /* vendor factory frequency */

/* ---- Analog inputs ------------------------------------------------------ */
#define PIN_ADKEY1            26   /* GP26/ADC0, header J2 pin 12 [SCH] */
#define PIN_ADKEY2            27   /* GP27/ADC1, header J2 pin 13 [SCH] */
#define PIN_ADC_RESERVE       28   /* GP28/ADC2, header J2 pin 14 [SCH], unused */
#define PIN_VBAT_SENSE        29   /* GP29/ADC3 = BAT+ * 100K/(100K+100K) (R20/R19) [SCH] */
#define ADC_CH_ADKEY1         0
#define ADC_CH_ADKEY2         1
#define ADC_CH_VBAT           3
#define ADC_CH_TEMP           4
#define VBAT_DIVIDER_NUM      2    /* BAT+ = 2 * V(GP29) */

/* ---- Serial ------------------------------------------------------------- */
/* UART0 GP0/GP1 is hard-wired through 0R (R70/R83) to the CH340X USB-UART
 * bridge behind the second USB-C connector J15 [SCH]. Used for diagnostics. */
#define DIAG_UART             uart0
#define PIN_DIAG_UART_TX      0
#define PIN_DIAG_UART_RX      1
/* UART1 GP4/GP5 (J1) is reserved for the future ThinkNode link: NOT touched. */

/* ---- Exposed header J2 candidates for optional digital controls --------- */
/* GP2, GP3, GP6, GP7, GP19 are only routed to J2 [SCH]. They stay untouched
 * unless listed in CONFIG_DIGITAL_BUTTONS (config.h). */

#endif
