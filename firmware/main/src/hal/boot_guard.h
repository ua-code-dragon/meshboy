#ifndef BOOT_GUARD_H
#define BOOT_GUARD_H
/*
 * Guard against a hang while starting. It was made to find out why a CrowPanel
 * sometimes stayed dark after a restart (the answer is in usb_fix.c), and it stays
 * as a safety net: nobody should have to open the case to press RESET.
 *
 * The watchdog is armed by the first code that runs, before the clocks are set
 * up, and is fed at every step of the start. A step that hangs leads to a new
 * start: after 9 s, or 19 s if it was before the clocks (measured). The number of the step is kept in a watchdog
 * register that survives the restart, so the next start can say where the last
 * one stopped: on the screen, over USB and with the command "boot".
 */
#include <stdbool.h>
typedef enum {
    BS_EARLY = 0, BS_MAIN, BS_SYSINFO, BS_BUS, BS_SD, BS_STDIO, BS_LCD, BS_LCD_FILL, BS_LIGHT, BS_CORE1, BS_FLASH,
    BS_TOUCH, BS_SETTINGS, BS_SPLASH, BS_COUNT,
    BS_PLANNED = 0xFD, BS_RUNNING = 0xFE, BS_NONE = 0xFF
} boot_step_t;
void guard_step(boot_step_t s);   /* this step begins */
void guard_feed(void);            /* inside a long step */
void guard_running(void);         /* start finished; the main loop feeds the watchdog now */
void guard_planned(void);         /* a restart on purpose follows */
/* Where the previous start stopped (BS_NONE = it did not), and how often in a row. */
boot_step_t guard_last_stop(unsigned *times);
const char *guard_step_name(boot_step_t s);
/* Program address at that moment: a crash (hard fault) is caught at once, a
 * freeze by an interrupt of the highest priority 6 s after the start. */
typedef struct {
    char kind;             /* 'C' crash, 'F' freeze, 'P' panic() of the SDK, 0 = not known */
    unsigned core;
    unsigned long pc, lr;  /* panic: lr = who called it */
    unsigned long psr;     /* exception number; panic: first argument */
    const char *text;      /* panic message or NULL */
} guard_place_t;
guard_place_t guard_place(void);
void guard_test(boot_step_t s);   /* restart and hang there once, to test the guard */
#endif
