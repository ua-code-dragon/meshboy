/*
 * MESHBOY-DIAG: standalone acceptance / AD KEY characterisation firmware for
 * the Elecrow CrowPanel Pico HMI 3.5" (DIS01135P, RP2040, ILI9488 + XPT2046).
 * Project documentation: docs/ in the repository root; this firmware: README.md
 *
 * Boot order is chosen for bus safety:
 *   1. buzzer + backlight pins forced low, all SPI chip-selects high
 *   2. a microSD card (if any) is put into SPI mode before LCD traffic
 *   3. LCD init, backlight on, touch, flash ID, persisted calibrations
 *   4. 3 s recovery window on the splash screen: touch & hold anywhere ->
 *      touch calibration (works without any valid calibration: only
 *      pressure is used)
 */
#include <stdio.h>
#include "build_info.h"
#include "config.h"
#include "core/results.h"
#include "gfx/gfx.h"
#include "hal/adc_sampler.h"
#include "hal/boot_trace.h"
#include "hal/lcd_ili9488.h"
#include "hal/outputs.h"
#include "hal/sd_spi.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "hal/touch_xpt2046.h"
#include "hardware/watchdog.h"
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/page_touch.h"
#include "ui/screensaver.h"
#include "ui/splash.h"
#include "ui/touch_input.h"
#include "ui/ui.h"

static bool boot_recovery_window(void)
{
    splash_draw();
    uint64_t start = time_us_64();
    uint64_t held_since = 0;
    while (time_us_64() - start < CFG_RECOVERY_WINDOW_MS * 1000ull) {
        /* The AD KEY sampler already runs (200 Hz into a 2.56 s ring): drain it
         * here too, or ~0.8 s of samples are dropped on every boot. */
        adk_rt_service(time_us_64());
        splash_countdown(CFG_RECOVERY_WINDOW_MS - (uint32_t)((time_us_64() - start) / 1000u));
        uint16_t z = touch_read_z();
        if (z > tin_cal()->z_threshold) {
            if (!held_since) held_since = time_us_64();
            uint32_t h = (uint32_t)((time_us_64() - held_since) / 1000u);
            splash_holding(h, z);
            if (h >= CFG_RECOVERY_HOLD_MS) {
                return true;
            }
        } else {
            held_since = 0;
        }
        sleep_ms(20);
    }
    return false;
}

int main(void)
{
    boot_trace_init();
    sysinfo_early();
    boot_trace("sysinfo");
    outputs_early_safe();
    bus_init();            /* all chip selects high before any clock */
    boot_trace("bus");
    sd_early_park();
    boot_trace("sd_park");
    stdio_init_all();
    boot_trace("stdio");
    results_init();

    lcd_init();
    lcd_fill_screen(C_BG);
    boot_trace("lcd");
    backlight_init();
    backlight_set_pct(100);
    buzzer_init();
    sysinfo_read_flash_id();
    boot_trace("flash_id");
    tin_init();
    adk_rt_init();
    boot_trace("touch+adkey");

    const sysinfo_t *si = sysinfo_get();
    printf("\n%s %s build %s (%s, %s) lang %s\n", FW_NAME, FW_VERSION, BUILD_ID, BUILD_SDK,
           BUILD_COMPILER, BUILD_LANG);
    printf("reset: %s, boot #%lu, flash JEDEC %02X %02X %02X\n", sysinfo_reset_cause(),
           (unsigned long)si->boot_count, si->jedec[0], si->jedec[1], si->jedec[2]);
    printf("touch: %s; type 'help' for commands\n", tin_cal_state_name());

    if (si->prev_soak_interrupted) {
        results_set(T_SOAK, TS_FAIL, 0, TXT_SYS_SOAK_RESET, sysinfo_reset_cause_text());
    }
#if CFG_DIGITAL_BUTTON_COUNT == 0
    results_set(T_DIGITAL_BTN, TS_BLOCKED, 0, "%s", TXT_BTN_NONE);
#endif

    boot_trace("splash");
    bool recover = boot_recovery_window();
    watchdog_enable(CFG_WATCHDOG_MS, true);
    if (recover) {
        page_touch_start_calibration();
    } else {
        ui_goto(&page_menu);
    }
    saver_init(time_us_64());
    boot_trace(recover ? "ready (touch calibration)" : "ready (menu)");
    app_run();
}
