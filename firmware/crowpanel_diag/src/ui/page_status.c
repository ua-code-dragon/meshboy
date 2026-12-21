#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "core/utf8.h"
#include "build_info.h"
#include "config.h"
#include "hal/adc_sampler.h"
#include "hal/outputs.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "hardware/watchdog.h"
#include "lang/lang.h"
#include "page_adkey.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "touch_input.h"
#include "ui.h"

enum { V_INFO, V_CHECKS };
static int s_view;
static uint64_t s_next_refresh;
/* backlight sequence */
static int s_bl_step = -1;
static uint64_t s_bl_next;
static bool s_awaiting_beep, s_awaiting_bl;

enum { B_INFO, B_CHECKS, B_BEEP, B_BEEP_YES, B_BEEP_NO, B_BL, B_BL_YES, B_BL_NO,
       B_RST_OK, B_RST_FAIL, B_REBOOT, B_BOOTSEL };

static const ui_btn_t k_tabs[] = {
    {{300, 34, 86, 30}, TXT_STATUS_INFO, B_INFO},
    {{390, 34, 86, 30}, TXT_STATUS_CHECKS, B_CHECKS},
};
static const ui_btn_t k_checks[] = {
    {{8, 92, 150, 36}, TXT_STATUS_BEEP, B_BEEP},
    {{170, 92, 140, 36}, TXT_STATUS_HEARD_YES, B_BEEP_YES},
    {{320, 92, 150, 36}, TXT_STATUS_HEARD_NO, B_BEEP_NO},
    {{8, 156, 150, 36}, TXT_STATUS_BL_TEST, B_BL},
    {{170, 156, 140, 36}, TXT_STATUS_DIMMED_YES, B_BL_YES},
    {{320, 156, 150, 36}, TXT_STATUS_NO_CHANGE, B_BL_NO},
    {{8, 238, 150, 36}, TXT_STATUS_PERSIST_OK, B_RST_OK},
    {{170, 238, 140, 36}, TXT_STATUS_PERSIST_FAIL, B_RST_FAIL},
    {{8, 280, 150, 36}, TXT_STATUS_REBOOT, B_REBOOT},
    {{170, 280, 140, 36}, TXT_STATUS_BOOTSEL, B_BOOTSEL},
};
#define NCHECKS (int)(sizeof(k_checks) / sizeof(k_checks[0]))

#define LINE_W (LCD_W - 12)

/* s as it fits in room px: if too wide, cut after the last whole letter that
 * fits and ended with "..." (U+2026) in out (cap bytes; out may be s) */
static const char *fit(char *out, size_t cap, const char *s, int room)
{
    static const char ell[] = "\xE2\x80\xA6";
    if (gfx_text_width(s, 1) <= room) return s;
    room -= gfx_text_width(ell, 1);
    size_t len = strlen(s), i = 0;
    int w = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) n = 1;
        char g[5] = {0};
        memcpy(g, s + i, (size_t)n);
        w += gfx_text_width(g, 1);
        if (w > room || i + (size_t)n + sizeof(ell) > cap) break;
        i += (size_t)n;
    }
    while (i > 0 && s[i - 1] == ' ') i--;
    memmove(out, s, i);
    memcpy(out + i, ell, sizeof(ell));
    return out;
}

static void line(int row, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void line(int row, const char *fmt, ...)
{
    char buf[192]; /* UTF-8: 2 bytes a Cyrillic letter */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    utf8_trim_partial(buf);
    gfx_text(6, 68 + row * 17, fit(buf, sizeof(buf), buf, LINE_W), C_FG, C_BG, 1, LINE_W);
}

static void draw_info(void)
{
    const sysinfo_t *si = sysinfo_get();
    adcs_stats_t as;
    adcs_get_stats(&as);
    const loop_stats_t *ls = app_loop_stats();
    uint32_t up = app_uptime_ms() / 1000u;
    float vref = CFG_ADC_VREF_NOMINAL_MV / 1000.0f;
    float vbat = adcs_vbat_raw() * vref / 4096.0f * VBAT_DIVIDER_NUM;
    float vt = adcs_temp_raw() * vref / 4096.0f;
    float temp = 27.0f - (vt - 0.706f) / 0.001721f;
    int p, f, b, n;
    results_counts(&p, &f, &b, &n);
    /* the language of the screen, in the free room left of the tabs */
    gfx_textf(6, 41, C_DIM, C_BG, 1, 288, TXT_STATUS_LANG, LANG_CODE);
    line(0, TXT_STATUS_BUILD, BUILD_ID);
    line(1, "%s, %s", BUILD_SDK, BUILD_COMPILER);
    line(2, TXT_STATUS_UPTIME, (unsigned long)up, (unsigned long)si->boot_count,
         sysinfo_reset_cause_text());
    line(3, TXT_STATUS_BOARD, si->board_id);
    line(4, TXT_STATUS_FLASH, si->jedec[0], si->jedec[1], si->jedec[2],
         sysinfo_flash_vendor_text(), (unsigned long)(si->flash_bytes_jedec / 1024u));
    line(5, TXT_STATUS_LCD, (unsigned long)(bus_actual_hz(BUS_LCD) / 1000000u),
         (unsigned long)(bus_actual_hz(BUS_LCD) % 1000000u / 10000u));
    line(6, TXT_STATUS_TOUCH, (unsigned long)(bus_actual_hz(BUS_TOUCH) / 1000u),
         tin_cal_state_text());
    line(7, TXT_STATUS_SD, app_sd_state_text(),
         (unsigned long)(bus_actual_hz(BUS_SD_SLOW) / 1000u),
         (unsigned long)(bus_actual_hz(BUS_SD_FAST) / 1000u), app_sd_last_error_text());
    line(8, "AD KEY: %s", adk_rt_cal_state_text());
    line(9, TXT_STATUS_ADC, (unsigned long)as.rate_hz, (unsigned long)as.total,
         (unsigned long)as.dropped, (unsigned long)as.late, (unsigned long)as.missed_periods);
    line(10, TXT_STATUS_VBAT, (double)vbat, (double)temp);
    line(11, TXT_STATUS_RAM, (unsigned long)(sysinfo_static_ram() / 1024u),
         (unsigned long)sysinfo_heap_used(), (unsigned long)sysinfo_stack_used(),
         (unsigned long)si->stack_total);
    line(12, TXT_STATUS_LOOP, (unsigned long)ls->max_loop_us,
         (unsigned long)ls->max_loop_us_ever, (unsigned long)bus_conflicts());
    line(13, TXT_STATUS_RESULTS, p, f, b, n);
}

static void draw_checks(void)
{
    ui_draw_btns(k_checks, NCHECKS);
    const test_result_t *bz = results_get(T_BUZZER), *bl = results_get(T_BACKLIGHT),
                        *rs = results_get(T_RESET);
    gfx_text(8, 72, TXT_STATUS_BUZZER_HINT, C_DIM, C_BG, 1, 0);
    gfx_textf(8, 130, ui_status_color(bz->st), C_BG, 1, 220, TXT_STATUS_BUZZER_ST,
              results_status_text(bz->st));
    gfx_textf(240, 130, ui_status_color(bl->st), C_BG, 1, 230, TXT_STATUS_BL_ST,
              results_status_text(bl->st));
    gfx_text(8, 196, TXT_STATUS_RESET_HINT1, C_DIM, C_BG, 1, LCD_W - 16);
    gfx_text(8, 214, TXT_STATUS_RESET_HINT2, C_DIM, C_BG, 1, LCD_W - 16);
    gfx_textf(320, 246, ui_status_color(rs->st), C_BG, 1, 150, "%s",
              results_status_text(rs->st));
}

static void draw(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_STATUS_TITLE, true);
    ui_draw_btns(k_tabs, 2);
    if (s_view == V_INFO) {
        draw_info();
    } else {
        draw_checks();
    }
}

static void enter(void)
{
    s_bl_step = -1;
    draw();
}

static void leave(void)
{
    if (s_bl_step >= 0) {
        backlight_set_pct(100);
        s_bl_step = -1;
    }
    s_awaiting_beep = s_awaiting_bl = false;
    results_abandon(T_BUZZER, app_uptime_ms(), TXT_STATUS_LEFT);
    results_abandon(T_BACKLIGHT, app_uptime_ms(), TXT_STATUS_LEFT);
}

static const uint8_t k_bl_seq[] = {100, 50, 10, 0, 100};

static void tick(uint64_t now)
{
    ui_header_clock(now);
    if (s_bl_step >= 0 && now >= s_bl_next) {
        s_bl_step++;
        if (s_bl_step >= (int)sizeof(k_bl_seq)) {
            s_bl_step = -1;
            backlight_set_pct(100);
            s_awaiting_bl = true;
            ui_footer(TXT_STATUS_BL_ASK, C_ACCENT);
        } else {
            backlight_set_pct(k_bl_seq[s_bl_step]);
            /* 'off' lasts only 0.7 s so nobody is left with a dark screen */
            s_bl_next = now + (k_bl_seq[s_bl_step] == 0 ? 700000u : 1000000u);
        }
    }
    if (s_view == V_INFO && now >= s_next_refresh) {
        s_next_refresh = now + 1000000u;
        draw_info();
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_tabs, 2, ev);
    if (id == B_INFO || id == B_CHECKS) {
        s_view = (id == B_INFO) ? V_INFO : V_CHECKS;
        draw();
        return;
    }
    if (s_view != V_CHECKS) {
        return;
    }
    id = ui_btn_event(k_checks, NCHECKS, ev);
    uint32_t t = app_uptime_ms();
    switch (id) {
    case B_BEEP:
        buzzer_beep(2700, 300);
        s_awaiting_beep = true;
        results_set(T_BUZZER, TS_RUNNING, t, "%s", TXT_STATUS_AWAITING);
        break;
    case B_BEEP_YES:
    case B_BEEP_NO:
        if (!s_awaiting_beep) {
            ui_footer(TXT_STATUS_BEEP_FIRST, C_ACCENT);
            return;
        }
        s_awaiting_beep = false;
        results_set(T_BUZZER, id == B_BEEP_YES ? TS_PASS : TS_FAIL, t, TXT_STATUS_OPERATOR,
                    id == B_BEEP_YES ? TXT_STATUS_HEARD : TXT_STATUS_NO_SOUND);
        break;
    case B_BL:
        s_bl_step = 0;
        backlight_set_pct(k_bl_seq[0]);
        s_bl_next = time_us_64() + 1000000u;
        results_set(T_BACKLIGHT, TS_RUNNING, t, "%s", TXT_STATUS_SEQ_RUNNING);
        break;
    case B_BL_YES:
    case B_BL_NO:
        if (!s_awaiting_bl) {
            ui_footer(TXT_STATUS_BL_FIRST, C_ACCENT);
            return;
        }
        s_awaiting_bl = false;
        results_set(T_BACKLIGHT, id == B_BL_YES ? TS_PASS : TS_FAIL, t, TXT_STATUS_OPERATOR,
                    id == B_BL_YES ? TXT_STATUS_DIMMING_SEEN : TXT_STATUS_NO_DIMMING);
        break;
    case B_RST_OK:
    case B_RST_FAIL:
        results_set(T_RESET, id == B_RST_OK ? TS_PASS : TS_FAIL, t, TXT_STATUS_RESET_REASON,
                    (unsigned long)sysinfo_get()->boot_count, sysinfo_reset_cause_text());
        break;
    case B_REBOOT:
        watchdog_reboot(0, 0, 10);
        for (;;) tight_loop_contents();
        break;
    case B_BOOTSEL:
        lcd_fill_screen(C_BG);
        gfx_text(20, 140, TXT_STATUS_BOOTSEL_MSG, C_FG, C_BG, 1, 0);
        sleep_ms(200);
        reset_usb_boot(0, 0);
        break;
    default:
        return;
    }
    if (id >= 0) {
        draw_checks();
    }
}

const page_t page_status = {"status", enter, leave, tick, touch};
