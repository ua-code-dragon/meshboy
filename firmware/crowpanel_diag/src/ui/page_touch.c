/* Touch: raw view, 5-point calibration (LSQ affine + leave-one-out check,
 * confirm-or-revert), 3x3 verification, freehand trace / drag / hold / taps. */
#include "page_touch.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "hal/persist.h"
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "touch_input.h"
#include "ui.h"

enum { S_MENU, S_RAW, S_CAL, S_CAL_FAIL, S_CAL_CONFIRM, S_CAL_SAVE, S_VERIFY, S_VERIFY_RESULT,
       S_TRACE };
static int s_state;

/* sample collection during one press */
#define MAXS 128
static uint16_t s_sx[MAXS], s_sy[MAXS];
static int s_ns, s_skip;

/* calibration */
#define NCAL 5
static const int16_t k_cal_pts[NCAL][2] = {{40, 40}, {440, 40}, {40, 280}, {440, 280}, {240, 160}};
static int s_cal_i;
static float s_crx[NCAL], s_cry[NCAL];
static touch_cal_t s_backup, s_new;
static tin_cal_state_t s_backup_state;
static uint64_t s_confirm_deadline;
static char s_cal_msg[192]; /* UTF-8: 2 bytes a Cyrillic letter */
static uint64_t s_cal_hold_start;
static bool s_need_release; /* ignore a press already in progress (boot recovery hold) */
static const rect_t k_confirm = {300, 200, 150, 70};

/* verification */
#define NVER 9
static const int16_t k_ver_pts[NVER][2] = {{20, 20},  {240, 20},  {459, 20},
                                          {20, 160}, {240, 160}, {459, 160},
                                          {20, 299}, {240, 299}, {459, 299}};
static int s_ver_i, s_ver_round;
static touch_verify_t s_ver;
static float s_ver_err[NVER][CFG_TOUCH_VERIFY_ROUNDS];

/* trace */
static int16_t s_tx, s_ty;
static bool s_tpen;
static uint32_t s_t_max_hold, s_t_taps;
static uint64_t s_t_last_down;
static uint32_t s_t_last_interval;

enum { B_RAW, B_CAL, B_VER, B_TRACE, B_SAVE, B_ERASE, B_RETRY, B_CANCEL, B_DOSAVE, B_NOSAVE,
       B_TCLEAR, B_TOK, B_TFAIL, B_VAGAIN };

static const ui_btn_t k_menu_btns[] = {
    {{10, 40, 145, 50}, TXT_TOUCH_BTN_RAW, B_RAW},
    {{167, 40, 145, 50}, TXT_TOUCH_BTN_CAL, B_CAL},
    {{324, 40, 145, 50}, TXT_TOUCH_BTN_VERIFY, B_VER},
    {{10, 98, 145, 50}, TXT_TOUCH_BTN_TRACE, B_TRACE},
    {{167, 98, 145, 50}, TXT_TOUCH_BTN_SAVE, B_SAVE},
    {{324, 98, 145, 50}, TXT_TOUCH_BTN_ERASE, B_ERASE},
};
static const ui_btn_t k_fail_btns[] = {
    {{60, 220, 160, 50}, TXT_TOUCH_BTN_RETRY, B_RETRY},
    {{260, 220, 160, 50}, TXT_TOUCH_BTN_CANCEL, B_CANCEL},
};
static const ui_btn_t k_save_btns[] = {
    {{60, 220, 160, 50}, TXT_TOUCH_BTN_TO_FLASH, B_DOSAVE},
    {{260, 220, 160, 50}, TXT_TOUCH_BTN_NOT_NOW, B_NOSAVE},
};
static const ui_btn_t k_trace_btns[] = {
    {{200, 0, 80, HEADER_H}, TXT_TOUCH_BTN_CLEAR, B_TCLEAR},
    {{284, 0, 96, HEADER_H}, TXT_TOUCH_BTN_TRACE_OK, B_TOK},
    {{384, 0, 96, HEADER_H}, TXT_TOUCH_BTN_TRACE_FAIL, B_TFAIL},
};
static const ui_btn_t k_vres_btns[] = {
    {{300, 270, 170, 44}, TXT_TOUCH_BTN_VER_AGAIN, B_VAGAIN},
};

static void draw_menu(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_TOUCH_TITLE, true);
    ui_draw_btns(k_menu_btns, 6);
    const touch_cal_t *c = tin_cal();
    gfx_textf(10, 160, C_FG, C_BG, 1, 460, TXT_TOUCH_CAL_STATE, tin_cal_state_text());
    gfx_textf(10, 178, C_DIM, C_BG, 1, 460, TXT_TOUCH_FIT_X, (double)c->m.a, (double)c->m.b,
              (double)c->m.c);
    gfx_textf(10, 196, C_DIM, C_BG, 1, 460, TXT_TOUCH_FIT_Y, (double)c->m.d, (double)c->m.e,
              (double)c->m.f, c->rotation, c->z_threshold);
    if (c->source == TCAL_SRC_USER) {
        gfx_textf(10, 214, C_DIM, C_BG, 1, 460, TXT_TOUCH_FIT_ERR, (double)c->rms_err_px,
                  (double)c->max_err_px);
    }
    const test_status_t st[3] = {results_get(T_TOUCH_CAL)->st, results_get(T_TOUCH_VERIFY)->st,
                                 results_get(T_TOUCH_TRACE)->st};
    gfx_textf(10, 240, ui_status_color(st[0]), C_BG, 1, 460, TXT_TOUCH_ST_CAL,
              results_status_text(st[0]), results_get(T_TOUCH_CAL)->reason);
    gfx_textf(10, 258, ui_status_color(st[1]), C_BG, 1, 460, TXT_TOUCH_ST_VERIFY,
              results_status_text(st[1]), results_get(T_TOUCH_VERIFY)->reason);
    gfx_textf(10, 276, ui_status_color(st[2]), C_BG, 1, 460, TXT_TOUCH_ST_TRACE,
              results_status_text(st[2]), results_get(T_TOUCH_TRACE)->reason);
    ui_footer(TXT_TOUCH_RECOVERY, C_DIM);
}

static void draw_target(int x, int y, uint16_t c)
{
    gfx_cross(x, y, 14, c);
    gfx_rect(x - 6, y - 6, 13, 13, c);
}

static void collect_reset(void)
{
    s_ns = 0;
    s_skip = 3; /* drop first polls after contact (film settling) */
}

/* append one raw sample while pressed; called from tick */
static void collect(void)
{
    const touch_raw_t *r = tin_raw();
    if (!tin_pressed() || !r->pressed) return;
    if (s_skip > 0) { s_skip--; return; }
    if (s_ns < MAXS) {
        s_sx[s_ns] = r->x;
        s_sy[s_ns] = r->y;
        s_ns++;
    }
}

static int cmp_u16(const void *a, const void *b)
{
    return (int)*(const uint16_t *)a - (int)*(const uint16_t *)b;
}

/* median + outlier rejection; returns false if unstable / too few */
static bool collect_result(float *mx, float *my, int *used)
{
    if (s_ns < 6) return false;
    static uint16_t tx[MAXS], ty[MAXS];
    memcpy(tx, s_sx, s_ns * 2);
    memcpy(ty, s_sy, s_ns * 2);
    qsort(tx, s_ns, 2, cmp_u16);
    qsort(ty, s_ns, 2, cmp_u16);
    float medx = tx[s_ns / 2], medy = ty[s_ns / 2];
    double sx = 0, sy = 0;
    int n = 0;
    for (int i = 0; i < s_ns; i++) {
        if (fabsf(s_sx[i] - medx) <= 30 && fabsf(s_sy[i] - medy) <= 30) {
            sx += s_sx[i];
            sy += s_sy[i];
            n++;
        }
    }
    *used = n;
    if (n < 6 || n * 4 < s_ns * 3) return false; /* >25 % outliers: unstable */
    *mx = (float)(sx / n);
    *my = (float)(sy / n);
    return true;
}

static void cal_draw_step(void)
{
    lcd_fill_screen(C_BG);
    gfx_textf(110, 120, C_FG, C_BG, 1, 0, TXT_TOUCH_CAL_STEP, s_cal_i + 1, NCAL);
    gfx_text(70, 140, TXT_TOUCH_CAL_HOLD1, C_FG, C_BG, 1, 0);
    gfx_text(70, 158, TXT_TOUCH_CAL_HOLD2, C_FG, C_BG, 1, 0);
    gfx_text(70, 186, TXT_TOUCH_CAL_CANCEL, C_DIM, C_BG, 1, 0);
    if (s_cal_msg[0]) gfx_text(70, 210, s_cal_msg, C_ACCENT, C_BG, 1, 0);
    if (s_need_release) gfx_text(70, 230, TXT_TOUCH_CAL_RELEASE, C_RED, C_BG, 1, 0);
    draw_target(k_cal_pts[s_cal_i][0], k_cal_pts[s_cal_i][1], C_ACCENT);
}

static void cal_begin(void)
{
    s_backup = *tin_cal();
    s_backup_state = tin_cal_state();
    s_cal_i = 0;
    s_cal_msg[0] = '\0';
    s_state = S_CAL;
    collect_reset();
    s_need_release = tin_pressed() || touch_read_z() > tin_cal()->z_threshold;
    results_set(T_TOUCH_CAL, TS_RUNNING, app_uptime_ms(), "%s", TXT_TOUCH_R_COLLECTING);
    cal_draw_step();
}

void page_touch_start_calibration(void)
{
    ui_goto(&page_touch);
    cal_begin();
}

static void cal_finish(void)
{
    float dx[NCAL], dy[NCAL];
    for (int i = 0; i < NCAL; i++) {
        dx[i] = k_cal_pts[i][0];
        dy[i] = k_cal_pts[i][1];
    }
    touch_affine_t m;
    float rms = 0, mx = 0, loo = 0;
    int worst = -1;
    bool ok = touchcal_solve(s_crx, s_cry, dx, dy, NCAL, &m);
    if (ok) {
        touchcal_residuals(&m, s_crx, s_cry, dx, dy, NCAL, &rms, &mx, NULL);
        ok = touchcal_loo(s_crx, s_cry, dx, dy, NCAL, &loo, &worst);
    }
    lcd_fill_screen(C_BG);
    ui_header(TXT_TOUCH_RESULT_TITLE, false);
    if (!ok || !touchcal_plausible(&m) || loo > CFG_TOUCH_CAL_MAX_RESID_PX) {
        s_state = S_CAL_FAIL;
        snprintf(s_cal_msg, sizeof(s_cal_msg), TXT_TOUCH_REJECTED,
                 !ok ? TXT_TOUCH_REJ_SINGULAR : !touchcal_plausible(&m) ? TXT_TOUCH_REJ_SCALE
                                                                        : TXT_TOUCH_REJ_TAP);
        gfx_text(20, 60, s_cal_msg, C_RED, C_BG, 1, 0);
        gfx_textf(20, 84, C_FG, C_BG, 1, 0, TXT_TOUCH_LOO_FAIL, (double)loo, worst + 1,
                  (double)CFG_TOUCH_CAL_MAX_RESID_PX);
        gfx_text(20, 108, TXT_TOUCH_PREV_ACTIVE, C_FG, C_BG, 1, 0);
        results_set(T_TOUCH_CAL, TS_FAIL, app_uptime_ms(), TXT_TOUCH_R_REJECTED, (double)loo);
        tin_set_cal(&s_backup, s_backup_state);
        ui_draw_btns(k_fail_btns, 2);
        return;
    }
    memset(&s_new, 0, sizeof(s_new));
    s_new.version = TOUCHCAL_VERSION;
    s_new.rotation = 1;
    s_new.source = TCAL_SRC_USER;
    s_new.npoints = NCAL;
    s_new.m = m;
    s_new.rms_err_px = rms;
    s_new.max_err_px = loo;
    s_new.z_threshold = s_backup.z_threshold;
    s_new.width = LCD_W;
    s_new.height = LCD_H;
    tin_set_cal(&s_new, TIN_CAL_UNSAVED);
    s_state = S_CAL_CONFIRM;
    s_confirm_deadline = time_us_64() + CFG_TOUCH_CAL_CONFIRM_S * 1000000ull;
    gfx_textf(20, 50, C_FG, C_BG, 1, 0, TXT_TOUCH_FIT_RESULT, (double)rms, (double)loo);
    gfx_text(20, 80, TXT_TOUCH_NEW_ACTIVE, C_FG, C_BG, 1, 0);
    gfx_text(20, 100, TXT_TOUCH_KEEP_HINT1, C_ACCENT, C_BG, 1, 0);
    gfx_textf(20, 118, C_ACCENT, C_BG, 1, 0, TXT_TOUCH_KEEP_HINT2, CFG_TOUCH_CAL_CONFIRM_S);
    gfx_button(&k_confirm, TXT_TOUCH_BTN_KEEP, C_BG, C_FG, C_ACCENT, 2);
}

static void ver_draw_target(void)
{
    lcd_fill_screen(C_BG);
    gfx_textf(140, 130, C_FG, C_BG, 1, 0, TXT_TOUCH_VER_STEP, s_ver_round + 1,
              CFG_TOUCH_VERIFY_ROUNDS, s_ver_i + 1, NVER);
    gfx_text(140, 150, TXT_TOUCH_VER_TAP, C_FG, C_BG, 1, 0);
    draw_target(k_ver_pts[s_ver_i][0], k_ver_pts[s_ver_i][1], C_ACCENT);
}

static void ver_begin(void)
{
    s_state = S_VERIFY;
    s_ver_i = 0;
    s_ver_round = 0;
    touchverify_init(&s_ver, CFG_TOUCH_VERIFY_TOL_PX);
    collect_reset();
    results_set(T_TOUCH_VERIFY, TS_RUNNING, app_uptime_ms(), "%s", TXT_TOUCH_R_VER_RUNNING);
    ver_draw_target();
}

static void ver_result(void)
{
    s_state = S_VERIFY_RESULT;
    lcd_fill_screen(C_BG);
    ui_header(TXT_TOUCH_VER_TITLE, true);
    static const char *const rows[3] = {TXT_TOUCH_VER_TOP, TXT_TOUCH_VER_MIDDLE,
                                        TXT_TOUCH_VER_BOTTOM};
    static const char *const cols[3] = {TXT_TOUCH_VER_LEFT, TXT_TOUCH_VER_CENTRE,
                                        TXT_TOUCH_VER_RIGHT};
    gfx_text(10, 40, TXT_TOUCH_VER_TABLE, C_ACCENT, C_BG, 1, 0);
    for (int c = 0; c < 3; c++) {
        /* right-aligned to the numbers below ("%5.1f" = 40 px from x 226 + c * 72) */
        gfx_text(266 + c * 72 - gfx_text_width(cols[c], 1), 40, cols[c], C_ACCENT, C_BG, 1, 0);
    }
    for (int r = 0; r < 3; r++) {
        gfx_text(10, 60 + r * 20, rows[r], C_FG, C_BG, 1, 0);
        for (int c = 0; c < 3; c++) {
            int i = r * 3 + c;
            float worst = 0;
            for (int k = 0; k < CFG_TOUCH_VERIFY_ROUNDS; k++) {
                if (s_ver_err[i][k] > worst) worst = s_ver_err[i][k];
            }
            gfx_textf(226 + c * 72, 60 + r * 20,
                      worst <= CFG_TOUCH_VERIFY_TOL_PX ? C_GREEN : C_RED, C_BG, 1, 64, "%5.1f",
                      (double)worst);
        }
    }
    float pct = touchverify_pct(&s_ver);
    bool pass = touchverify_pass(&s_ver, 95.0f);
    gfx_textf(10, 140, C_FG, C_BG, 1, 0, TXT_TOUCH_VER_TAPS, s_ver.n, CFG_TOUCH_VERIFY_TOL_PX,
              s_ver.within, (double)pct);
    gfx_textf(10, 158, C_FG, C_BG, 1, 0, TXT_TOUCH_VER_MEAN,
              (double)(s_ver.n ? s_ver.err_sum / s_ver.n : 0), (double)s_ver.err_max);
    gfx_text(10, 176, pass ? TXT_TOUCH_VER_PASS : TXT_TOUCH_VER_FAIL, pass ? C_GREEN : C_RED, C_BG,
             1, 0);
    results_set(T_TOUCH_VERIFY, pass ? TS_PASS : TS_FAIL, app_uptime_ms(), TXT_TOUCH_R_VER,
                (double)pct, CFG_TOUCH_VERIFY_TOL_PX, (double)s_ver.err_max);
    results_detail(T_TOUCH_VERIFY, TXT_TOUCH_D_VER, s_ver.n,
                   (double)(s_ver.n ? s_ver.err_sum / s_ver.n : 0), (double)s_ver.err_max,
                   tin_cal_state_text());
    ui_draw_btns(k_vres_btns, 1);
}

static void trace_draw(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_TOUCH_TRACE_TITLE, true);
    ui_draw_btns(k_trace_btns, 3);
    s_tpen = false;
}

static void trace_stats(uint64_t now)
{
    uint32_t hold = tin_pressed() ? (uint32_t)((now - s_t_last_down) / 1000u) : 0;
    /* one line of 59 columns: the press/release counters are on the raw view */
    gfx_textf(4, LCD_H - 18, C_DIM, C_BG, 1, LCD_W - 8, TXT_TOUCH_TRACE_STATS,
              (unsigned long)s_t_taps, (unsigned long)hold, (unsigned long)s_t_max_hold,
              (unsigned long)s_t_last_interval, s_tx, s_ty);
}

static void draw_raw_static(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_TOUCH_RAW_TITLE, true);
    gfx_text(8, LCD_H - 36, TXT_TOUCH_RAW_NOTE, C_DIM, C_BG, 1, 0);
}

static void enter(void)
{
    s_state = S_MENU;
    draw_menu();
}

static void leave(void)
{
    if (s_state == S_CAL || s_state == S_CAL_CONFIRM) {
        tin_set_cal(&s_backup, s_backup_state);
    }
    results_abandon(T_TOUCH_CAL, app_uptime_ms(), TXT_TOUCH_R_ABANDONED);
    results_abandon(T_TOUCH_VERIFY, app_uptime_ms(), TXT_TOUCH_R_ABANDONED);
}

static uint64_t s_next_raw;

static void tick(uint64_t now)
{
    switch (s_state) {
    case S_MENU:
    case S_VERIFY_RESULT:
        ui_header_clock(now);
        break;
    case S_RAW:
        if (now >= s_next_raw) {
            s_next_raw = now + 100000u;
            const touch_raw_t *r = tin_raw();
            int16_t x, y;
            tin_apply(r->x, r->y, &x, &y);
            gfx_textf(8, 44, C_FG, C_BG, 2, 0, TXT_TOUCH_RAW_XY, r->x, r->y);
            gfx_textf(8, 80, C_FG, C_BG, 2, 0, TXT_TOUCH_RAW_Z, r->z, r->spread);
            gfx_textf(8, 116, r->pressed ? C_GREEN : C_GRAY, C_BG, 1, 460, TXT_TOUCH_RAW_CONTACT,
                      r->pressed ? TXT_TOUCH_YES : TXT_TOUCH_NO,
                      r->penirq_low ? TXT_TOUCH_PENIRQ_LOW : TXT_TOUCH_PENIRQ_HIGH,
                      tin_cal()->z_threshold);
            gfx_textf(8, 136, C_FG, C_BG, 1, 460, TXT_TOUCH_RAW_CAL, x, y, tin_cal_state_text());
            gfx_textf(8, 156, C_DIM, C_BG, 1, 460, TXT_TOUCH_RAW_COUNTS,
                      (unsigned long)tin_polls(), (unsigned long)tin_downs(),
                      (unsigned long)tin_ups());
        }
        break;
    case S_CAL:
        if (s_need_release) {
            if (!tin_pressed() && touch_read_z() <= tin_cal()->z_threshold) {
                s_need_release = false;
                cal_draw_step();
            }
            break;
        }
        collect();
        if (tin_pressed()) {
            if (!s_cal_hold_start) s_cal_hold_start = now;
            if (s_ns >= 24) {
                draw_target(k_cal_pts[s_cal_i][0], k_cal_pts[s_cal_i][1], C_GREEN);
            }
            if (now - s_cal_hold_start > 5000000u) {
                tin_set_cal(&s_backup, s_backup_state);
                results_set(T_TOUCH_CAL, TS_NOT_RUN, app_uptime_ms(), "%s", TXT_TOUCH_R_CANCELLED);
                s_cal_hold_start = 0;
                enter();
            }
        } else {
            s_cal_hold_start = 0;
        }
        break;
    case S_CAL_CONFIRM:
        if (now >= s_confirm_deadline) {
            tin_set_cal(&s_backup, s_backup_state);
            results_set(T_TOUCH_CAL, TS_FAIL, app_uptime_ms(), "%s", TXT_TOUCH_R_REVERTED);
            enter();
            ui_footer(TXT_TOUCH_NOT_CONFIRMED, C_RED);
        } else {
            gfx_textf(20, 140, C_DIM, C_BG, 1, 200, TXT_TOUCH_REVERTING,
                      (unsigned long)((s_confirm_deadline - now) / 1000000u) + 1);
        }
        break;
    case S_VERIFY:
        collect();
        break;
    case S_TRACE:
        trace_stats(now);
        break;
    default:
        break;
    }
}

static void touch(const touch_ev_t *ev)
{
    switch (s_state) {
    case S_MENU: {
        if (ui_back_pressed(ev)) {
            ui_goto(&page_menu);
            return;
        }
        int id = ui_btn_event(k_menu_btns, 6, ev);
        if (id == B_RAW) {
            s_state = S_RAW;
            draw_raw_static();
        } else if (id == B_CAL) {
            cal_begin();
        } else if (id == B_VER) {
            ver_begin();
        } else if (id == B_TRACE) {
            s_state = S_TRACE;
            s_t_max_hold = s_t_taps = 0;
            trace_draw();
        } else if (id == B_SAVE) {
            if (tin_cal()->source != TCAL_SRC_USER) {
                ui_footer(TXT_TOUCH_NOTHING_TO_SAVE, C_ACCENT);
            } else {
                int rc = tin_save_cal();
                draw_menu();
                ui_footer(rc == 0 ? TXT_TOUCH_SAVED_CAL : TXT_TOUCH_SAVE_FAILED,
                          rc == 0 ? C_GREEN : C_RED);
            }
        } else if (id == B_ERASE) {
            tin_erase_cal();
            draw_menu();
            ui_footer(TXT_TOUCH_ERASED, C_ACCENT);
        }
        return;
    }
    case S_RAW:
        if (ui_back_pressed(ev)) {
            enter();
            return;
        }
        if (ev->type == TE_DOWN || ev->type == TE_MOVE) {
            gfx_cross(ev->x, ev->y, 3, C_ACCENT);
        }
        return;
    case S_CAL:
        if (s_need_release) {
            if (ev->type == TE_UP) {
                s_need_release = false;
                cal_draw_step();
            }
            return;
        }
        if (ev->type == TE_DOWN) {
            collect_reset();
        } else if (ev->type == TE_UP) {
            float mx, my;
            int used;
            if (collect_result(&mx, &my, &used)) {
                s_crx[s_cal_i] = mx;
                s_cry[s_cal_i] = my;
                s_cal_i++;
                s_cal_msg[0] = '\0';
                if (s_cal_i >= NCAL) {
                    cal_finish();
                    return;
                }
            } else {
                snprintf(s_cal_msg, sizeof(s_cal_msg), TXT_TOUCH_CAL_UNSTABLE, s_ns);
            }
            cal_draw_step();
        }
        return;
    case S_CAL_FAIL: {
        int id = ui_btn_event(k_fail_btns, 2, ev);
        if (id == B_RETRY) cal_begin();
        else if (id == B_CANCEL) enter();
        return;
    }
    case S_CAL_CONFIRM:
        if (ev->type == TE_UP && rect_hit(&k_confirm, ev->x, ev->y)) {
            results_set(T_TOUCH_CAL, TS_PASS, app_uptime_ms(), TXT_TOUCH_R_CAL_PASS,
                        (double)s_new.rms_err_px, (double)s_new.max_err_px);
            results_detail(T_TOUCH_CAL, "%s", TXT_TOUCH_D_CAL_TAP);
            s_state = S_CAL_SAVE;
            lcd_fill_screen(C_BG);
            ui_header(TXT_TOUCH_SAVE_TITLE, false);
            gfx_text(20, 60, TXT_TOUCH_SAVE_Q1, C_FG, C_BG, 1, 0);
            gfx_text(20, 78, TXT_TOUCH_SAVE_Q2, C_FG, C_BG, 1, 0);
            ui_draw_btns(k_save_btns, 2);
        }
        return;
    case S_CAL_SAVE: {
        int id = ui_btn_event(k_save_btns, 2, ev);
        if (id == B_DOSAVE) {
            int rc = tin_save_cal();
            results_detail(T_TOUCH_CAL, TXT_TOUCH_D_CAL_SAVE,
                           persist_status_text((persist_status_t)rc));
            enter();
            ui_footer(rc == 0 ? TXT_TOUCH_SAVED : TXT_TOUCH_SAVE_FAILED, rc == 0 ? C_GREEN : C_RED);
        } else if (id == B_NOSAVE) {
            enter();
        }
        return;
    }
    case S_VERIFY:
        if (ev->type == TE_DOWN) {
            collect_reset();
        } else if (ev->type == TE_UP) {
            float mx, my;
            int used;
            if (!collect_result(&mx, &my, &used)) {
                /* short tap: fall back to the release coordinate */
                int16_t x = ev->x, y = ev->y;
                mx = x; my = y;
            } else {
                int16_t x, y;
                tin_apply((uint16_t)lroundf(mx), (uint16_t)lroundf(my), &x, &y);
                mx = x; my = y;
            }
            float err;
            touchverify_add(&s_ver, k_ver_pts[s_ver_i][0], k_ver_pts[s_ver_i][1], mx, my, &err);
            s_ver_err[s_ver_i][s_ver_round] = err;
            if (++s_ver_i >= NVER) {
                s_ver_i = 0;
                if (++s_ver_round >= CFG_TOUCH_VERIFY_ROUNDS) {
                    ver_result();
                    return;
                }
            }
            ver_draw_target();
            gfx_cross((int)mx, (int)my, 5, err <= CFG_TOUCH_VERIFY_TOL_PX ? C_GREEN : C_RED);
            gfx_textf(140, 170, C_DIM, C_BG, 1, 0, TXT_TOUCH_VER_LAST, (double)err);
        }
        return;
    case S_VERIFY_RESULT: {
        if (ui_back_pressed(ev)) {
            enter();
            return;
        }
        if (ui_btn_event(k_vres_btns, 1, ev) == B_VAGAIN) ver_begin();
        return;
    }
    case S_TRACE: {
        if (ui_back_pressed(ev)) {
            enter();
            return;
        }
        int id = ui_btn_event(k_trace_btns, 3, ev);
        if (id == B_TCLEAR) {
            trace_draw();
            return;
        }
        if (id == B_TOK || id == B_TFAIL) {
            results_set(T_TOUCH_TRACE, id == B_TOK ? TS_PASS : TS_FAIL, app_uptime_ms(),
                        TXT_TOUCH_R_TRACE, (unsigned long)s_t_taps, (unsigned long)s_t_max_hold);
            enter();
            return;
        }
        if (ev->y < HEADER_H + 2) return;
        if (ev->type == TE_DOWN) {
            if (s_t_last_down) s_t_last_interval = (uint32_t)((ev->t_us - s_t_last_down) / 1000u);
            s_t_last_down = ev->t_us;
            s_tx = ev->x;
            s_ty = ev->y;
            s_tpen = true;
            lcd_fill_rect(ev->x - 1, ev->y - 1, 3, 3, C_ACCENT);
        } else if (ev->type == TE_MOVE && s_tpen) {
            if (ev->y > HEADER_H + 2 && ev->y < LCD_H - 20) {
                gfx_line(s_tx, s_ty, ev->x, ev->y, C_FG);
            }
            s_tx = ev->x;
            s_ty = ev->y;
        } else if (ev->type == TE_UP) {
            s_tpen = false;
            s_t_taps++;
            if (ev->hold_ms > s_t_max_hold) s_t_max_hold = ev->hold_ms;
            lcd_fill_rect(ev->x - 2, ev->y - 2, 5, 5, C_RED);
        }
        return;
    }
    default:
        return;
    }
}

const page_t page_touch = {"touch", enter, leave, tick, touch};
