/*
 * Soak test: cycles real page renders (menu, status, keyboard, AD KEY live)
 * plus a partial-update animation scene, keeps touch + ADC acquisition
 * running, and performs a non-destructive SD write/verify/delete every
 * CFG_SOAK_SD_PERIOD_S when a card is mounted. A watchdog-scratch flag marks
 * "soak running" so a reset during the soak is reported after reboot.
 */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "hal/adc_sampler.h"
#include "hal/fs.h"
#include "hal/sd_spi.h"
#include "hal/spi_bus.h"
#include "hal/sysinfo.h"
#include "lang/lang.h"
#include "page_adkey.h"
#include "sd_shared.h"
#include "touch_input.h"
#include "pico/stdlib.h"
#include "ui.h"

enum { S_SETUP, S_RUN, S_RESULT };
static int s_state;
static uint32_t s_minutes = CFG_SOAK_DEFAULT_MIN;
static uint64_t s_t0, s_end, s_next_scene, s_next_sd, s_next_bar;
static int s_scene;
static uint32_t s_scenes, s_frames, s_touches, s_sd_ok, s_sd_fail, s_errors;
static adcs_stats_t s_adc0;
static uint32_t s_bus0, s_unk0, s_sd_err0;
static sdc_job_t s_job;
static uint8_t s_buf[1024], s_exp[1024];
static int s_bx, s_by, s_vx = 6, s_vy = 4;
static bool s_cancelled;
static char s_reason[96]; /* UTF-8: 2 bytes a Cyrillic letter */

enum { B_M1, B_M5, B_M30, B_M60, B_START, B_STOP, B_DONE };
static const ui_btn_t k_setup_btns[] = {
    {{10, 60, 100, 44}, TXT_SOAK_1MIN, B_M1},
    {{124, 60, 100, 44}, TXT_SOAK_5MIN, B_M5},
    {{238, 60, 100, 44}, TXT_SOAK_30MIN, B_M30},
    {{352, 60, 118, 44}, TXT_SOAK_60MIN, B_M60},
    {{140, 230, 200, 56}, TXT_SOAK_START, B_START},
};
static const rect_t k_bar = {0, LCD_H - 22, LCD_W, 22};
static const ui_btn_t k_done_btn[] = {{{364, 284, 112, 34}, TXT_SOAK_DONE, B_DONE}};

static void draw_setup(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_SOAK_TITLE, true);
    ui_draw_btns(k_setup_btns, 5);
    gfx_textf(10, 116, C_ACCENT, C_BG, 1, 460, TXT_SOAK_DURATION, (unsigned long)s_minutes);
    gfx_text(10, 140, TXT_SOAK_HELP1, C_FG, C_BG, 1, 0);
    gfx_textf(10, 158, C_FG, C_BG, 1, 0, TXT_SOAK_HELP2, CFG_SOAK_SD_KIB, CFG_SOAK_SD_PERIOD_S);
    gfx_text(10, 176, TXT_SOAK_HELP3, C_FG, C_BG, 1, 0);
    gfx_text(10, 194, TXT_SOAK_HELP4, C_FG, C_BG, 1, 0);
}

static void bar(uint64_t now)
{
    uint32_t el = (uint32_t)((now - s_t0) / 1000000u);
    uint32_t left = now < s_end ? (uint32_t)((s_end - now) / 1000000u) : 0;
    adcs_stats_t as;
    adcs_get_stats(&as);
    lcd_fill_rect(0, LCD_H - 22, LCD_W, 2, C_ACCENT);
    gfx_textf(0, LCD_H - 20, C_BG, C_ACCENT, 1, LCD_W, TXT_SOAK_BAR,
              (unsigned long)(el / 60u), (unsigned long)(el % 60u), (unsigned long)(left / 60u),
              (unsigned long)(left % 60u), (unsigned long)s_sd_ok, (unsigned long)(s_sd_ok + s_sd_fail),
              (unsigned long)s_errors, (unsigned long)(as.dropped - s_adc0.dropped),
              (unsigned long)s_touches);
}

static void scene(int k)
{
    switch (k) {
    case 0: page_menu.enter(); break;
    case 1: page_status.enter(); break;
    case 2: page_keyboard.enter(); break;
    case 3:
        lcd_fill_screen(C_BG);
        gfx_text(8, 8, TXT_SOAK_SCENE, C_FG, C_BG, 1, 0);
        s_bx = 20;
        s_by = 60;
        break;
    case 4: page_adkey.enter(); break;
    }
}

static void finish(uint64_t now, bool cancelled)
{
    if (sdc_busy(&s_job)) sdc_cancel(&s_job, now);
    if (s_job.stage != SDC_IDLE && s_job.path[0]) fs_unlink(s_job.path);
    sysinfo_set_soak_flag(false);
    s_state = S_RESULT;
    s_cancelled = cancelled;
    adcs_stats_t as;
    adcs_get_stats(&as);
    const loop_stats_t *ls = app_loop_stats();
    uint32_t dropped = as.dropped - s_adc0.dropped, late = as.late - s_adc0.late;
    uint32_t bus = bus_conflicts() - s_bus0;
    uint32_t el = (uint32_t)((now - s_t0) / 1000000u);
    bool pass = !cancelled && s_sd_fail == 0 && dropped == 0 && bus == 0 && s_errors == 0;
    if (cancelled) snprintf(s_reason, sizeof(s_reason), TXT_SOAK_R_STOPPED, (unsigned long)el);
    else if (!pass) snprintf(s_reason, sizeof(s_reason), TXT_SOAK_R_ERRORS,
                             (unsigned long)s_sd_fail, (unsigned long)dropped, (unsigned long)bus);
    else snprintf(s_reason, sizeof(s_reason), TXT_SOAK_R_CLEAN, (unsigned long)s_minutes);
    results_set(T_SOAK, cancelled ? TS_NOT_RUN : pass ? TS_PASS : TS_FAIL, app_uptime_ms(), "%s",
                s_reason);
    results_detail(T_SOAK, TXT_SOAK_D,
                   (unsigned long)el, (unsigned long)s_scenes, (unsigned long)s_frames,
                   (unsigned long)s_sd_ok, (unsigned long)(s_sd_ok + s_sd_fail), (unsigned long)late,
                   (unsigned long)dropped, (unsigned long)ls->max_loop_us,
                   (unsigned long)sysinfo_heap_used(), (unsigned long)sysinfo_stack_used(),
                   (unsigned long)s_touches);
    lcd_fill_screen(C_BG);
    ui_header(TXT_SOAK_RESULT_TITLE, true);
    gfx_text(10, 40, cancelled ? TXT_SOAK_STOPPED : pass ? TXT_ST_PASS : TXT_ST_FAIL,
             cancelled ? C_ORANGE : pass ? C_GREEN : C_RED, C_BG, 2, 0);
    gfx_textf(10, 80, C_FG, C_BG, 1, 460, TXT_SOAK_ELAPSED,
              (unsigned long)el, (unsigned long)s_scenes, (unsigned long)s_frames);
    gfx_textf(10, 98, C_FG, C_BG, 1, 460, TXT_SOAK_SD,
              (unsigned long)s_sd_ok, (unsigned long)s_sd_fail,
              (unsigned long)(sd_error_count() - s_sd_err0));
    gfx_textf(10, 116, C_FG, C_BG, 1, 460, TXT_SOAK_ADC,
              (unsigned long)late, (unsigned long)dropped,
              (unsigned long)(adk_rt_counts()->unknown_faults - s_unk0));
    gfx_textf(10, 134, C_FG, C_BG, 1, 460, TXT_SOAK_LOOP,
              (unsigned long)ls->max_loop_us);
    gfx_textf(10, 152, C_FG, C_BG, 1, 460, TXT_SOAK_MEM,
              (unsigned long)sysinfo_heap_used(), (unsigned long)sysinfo_stack_used(),
              (unsigned long)bus);
    gfx_textf(10, 170, C_FG, C_BG, 1, 460, TXT_SOAK_TOUCHES, (unsigned long)s_touches);
    ui_draw_btns(k_done_btn, 1);
}

static void start(void)
{
    s_state = S_RUN;
    s_t0 = time_us_64();
    s_end = s_t0 + (uint64_t)s_minutes * 60000000ull;
    s_next_scene = 0;
    s_scene = 0;
    s_scenes = s_frames = s_touches = s_sd_ok = s_sd_fail = s_errors = 0;
    memset(&s_job, 0, sizeof(s_job));
    adcs_get_stats(&s_adc0);
    s_bus0 = bus_conflicts();
    s_unk0 = adk_rt_counts()->unknown_faults;
    s_sd_err0 = sd_error_count();
    app_loop_stats_reset_max();
    if (app_sd_state() != SDS_MOUNTED) app_sd_mount();
    s_next_sd = s_t0 + 5000000u;
    sysinfo_set_soak_flag(true);
    results_set(T_SOAK, TS_RUNNING, app_uptime_ms(), TXT_SOAK_R_RUNNING, (unsigned long)s_minutes);
}

static void sd_service(uint64_t now)
{
    if (app_sd_state() != SDS_MOUNTED) return;
    if (sdc_busy(&s_job)) {
        sdc_step(&s_job, now);
        if (!sdc_busy(&s_job)) {
            if (sdc_passed(&s_job)) {
                s_sd_ok++;
            } else {
                s_sd_fail++;
                s_errors++;
                app_note("soak SD check failed at %s err %d", sdc_stage_name(s_job.failed_stage),
                         s_job.err);
            }
            if (fs_unlink(s_job.path) != 0) {
                s_errors++;
            }
        }
        return;
    }
    if (now >= s_next_sd) {
        s_next_sd = now + CFG_SOAK_SD_PERIOD_S * 1000000ull;
        char path[32];
        if (sd_new_test_path(path, sizeof(path)) != 0) {
            s_sd_fail++;
            s_errors++;
            return;
        }
        sdc_io_t io;
        sd_io_for_handle(&io, 1);
        sdc_begin(&s_job, &io, path, (uint32_t)now, CFG_SOAK_SD_KIB * 1024u, sizeof(s_buf), s_buf,
                  s_exp, now);
    }
}

static void enter(void)
{
    s_state = S_SETUP;
    draw_setup();
}

static void leave(void)
{
    if (s_state == S_RUN) {
        finish(time_us_64(), true);
    }
}

static void tick(uint64_t now)
{
    if (s_state != S_RUN) {
        ui_header_clock(now);
        return;
    }
    if (now >= s_end) {
        finish(now, false);
        return;
    }
    if (now >= s_next_scene) {
        s_next_scene = now + 5000000u;
        scene(s_scene);
        s_scenes++;
        s_scene = (s_scene + 1) % 5;
        s_next_bar = 0;
    }
    int cur = (s_scene + 4) % 5;
    if (cur == 3) {
        int nx = s_bx + s_vx, ny = s_by + s_vy;
        if (nx < 0 || nx + 48 > LCD_W) { s_vx = -s_vx; nx = s_bx + s_vx; }
        if (ny < 30 || ny + 48 > LCD_H - 24) { s_vy = -s_vy; ny = s_by + s_vy; }
        lcd_fill_rect(s_bx, s_by, 48, 48, C_BG);
        lcd_fill_rect(nx, ny, 48, 48, (s_frames & 8) ? C_ACCENT : C_FG);
        s_bx = nx;
        s_by = ny;
        s_frames++;
    } else if (cur == 1 || cur == 4) {
        const page_t *p = (cur == 1) ? &page_status : &page_adkey;
        p->tick(now); /* live content updates */
    }
    sd_service(now);
    if (now >= s_next_bar) {
        s_next_bar = now + 500000u;
        bar(now);
    }
}

static void touch(const touch_ev_t *ev)
{
    if (s_state == S_RUN) {
        if (ev->type == TE_DOWN) s_touches++;
        if (ev->type == TE_UP && (rect_hit(&k_bar, ev->x, ev->y) || ev->hold_ms >= 3000)) {
            finish(time_us_64(), true);
        }
        return;
    }
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    if (s_state == S_SETUP) {
        int id = ui_btn_event(k_setup_btns, 5, ev);
        if (id == B_M1) s_minutes = 1;
        else if (id == B_M5) s_minutes = 5;
        else if (id == B_M30) s_minutes = 30;
        else if (id == B_M60) s_minutes = 60;
        else if (id == B_START) {
            start();
            return;
        }
        if (id >= 0) draw_setup();
    } else if (s_state == S_RESULT) {
        if (ui_btn_event(k_done_btn, 1, ev) == B_DONE) enter();
    }
}

const page_t page_soak = {"soak", enter, leave, tick, touch};
