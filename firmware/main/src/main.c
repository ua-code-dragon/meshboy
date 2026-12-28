/*
 * MESHBOY: main firmware for the Elecrow CrowPanel Pico HMI 3.5" with a
 * ThinkNode M2 as the radio. Three modes: configuration, chat, games.
 * Project documentation: docs/ in the repository root; this firmware: README.md
 *
 * The boot order is that of the diagnostic firmware (crowpanel_diag/src/main.c):
 * safe outputs, all chip selects high, SD card into SPI mode, display, touch.
 * Core 1 starts before the first flash access, because the SDK allows flash
 * operations only after it has joined the lock-out.
 */
#include <stdio.h>
#include "build_info.h"
#include "config.h"
#include "core/results.h"
#include "gfx/gfx.h"
#include "hal/adc_sampler.h"
#include "hal/boot_guard.h"
#include "hal/boot_trace.h"
#include "hal/lcd_ili9488.h"
#include "hal/outputs.h"
#include "hal/sd_spi.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "hal/touch_xpt2046.h"
#include "hardware/watchdog.h"
#include "lang/mb_lang.h"
#include "pico/stdlib.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/page_touch.h"
#include "ui/screensaver.h"
#include "ui/splash.h"
#include "ui/touch_input.h"
#include "hal/worker.h"
#include "ui/mb.h"
#include "ui/ui.h"

static bool boot_recovery_window(void)
{
    splash_draw();
    uint64_t start = time_us_64();
    uint64_t held_since = 0;
    while (time_us_64() - start < CFG_RECOVERY_WINDOW_MS * 1000ull) {
        guard_feed();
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
    guard_step(BS_MAIN);
    boot_trace_init();
    guard_step(BS_SYSINFO);
    sysinfo_early();
    guard_step(BS_BUS);
    outputs_early_safe();
    bus_init();            /* all chip selects high before any clock */
    guard_step(BS_SD);
    sd_early_park();
    guard_step(BS_STDIO);
    stdio_init_all();
    guard_step(BS_LCD);
    results_init();
    lcd_init();
    guard_step(BS_LCD_FILL);
    lcd_fill_screen(C_BG);
    guard_step(BS_LIGHT);
    backlight_init();
    backlight_set_pct(100);
    buzzer_init();
    guard_step(BS_CORE1);
    worker_init();
    guard_step(BS_FLASH);
    sysinfo_read_flash_id();
    guard_step(BS_TOUCH);
    tin_init();
    adk_rt_init();
    guard_step(BS_SETTINGS);

    const sysinfo_t *si = sysinfo_get();
    printf("\n%s %s build %s (%s, %s) lang %s\n", FW_NAME, FW_VERSION, BUILD_ID, BUILD_SDK,
           BUILD_COMPILER, BUILD_LANG);
    printf("reset: %s, boot #%lu, flash JEDEC %02X %02X %02X\n", sysinfo_reset_cause(),
           (unsigned long)si->boot_count, si->jedec[0], si->jedec[1], si->jedec[2]);
    printf("touch: %s; type 'help' for commands\n", tin_cal_state_name());

    if (si->prev_soak_interrupted) {
        results_set(T_SOAK, TS_FAIL, 0, TXT_SYS_SOAK_RESET, sysinfo_reset_cause_text());
    }
    mb_init();
    guard_step(BS_SPLASH);
    bool recover = boot_recovery_window();
    watchdog_enable(CFG_WATCHDOG_MS, true);
    if (recover) {
        page_touch_start_calibration();
    } else {
        /* a set-up device starts with the chat, a new one with the settings */
        mode_open(mb_settings_saved() && g_set.nick_set ? MODE_CHAT : MODE_CONFIG);
    }
    saver_init(time_us_64());
    guard_running();
    unsigned times;
    boot_step_t stop = guard_last_stop(&times);
    if (stop != BS_NONE) {
        printf("[boot] the previous start stopped at \"%s\", %u in a row; restarted by the guard\n",
               guard_step_name(stop), times);
        /* the step name is the English one of the [boot] log */
        toast(C_ORANGE, TXT_MAPP_RESTARTED, guard_step_name(stop));
    }
    boot_trace(recover ? "ready (touch calibration)" : "ready (menu)");
    app_run();
}
