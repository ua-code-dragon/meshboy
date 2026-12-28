/* Display tests: full-screen patterns with operator judgement, and measured
 * update rates (full-screen fill + partial-update animation). */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "core/utf8.h"
#include "hal/adc_sampler.h"
#include "hal/lcd_ili9488.h"
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "ui.h"

enum { S_MENU, S_PATTERN, S_JUDGE, S_SPEED_FILL, S_SPEED_ANIM, S_SPEED_RESULT };
enum { NPAT = 12 };
static int s_state, s_pat;

/* judgement: -1 unanswered, 0 no, 1 yes */
static int8_t s_ans[4];
static int s_dead = -1; /* -1 not inspected */
static const char *const k_q[4] = {
    TXT_DISP_Q_COLOUR,
    TXT_DISP_Q_ORIENT,
    TXT_DISP_Q_EDGES,
    TXT_DISP_Q_CLEAN,
};

/* speed measurement */
static int s_fill_i;
static uint64_t s_fill_total_us;
static uint32_t s_frames;
static uint64_t s_anim_t0, s_anim_end;
static int s_bx, s_by, s_vx, s_vy;
static uint32_t s_anim_max_frame_us;
static adcs_stats_t s_adc0, s_adc1;
static float s_fill_ms, s_anim_fps;

enum { B_PAT, B_SPEED, B_J0Y = 10, B_J0N = 20, B_DMINUS = 30, B_DPLUS, B_DNI, B_SAVE,
       B_ANIM_OK, B_ANIM_BAD };

static const ui_btn_t k_menu_btns[] = {
    {{20, 60, 210, 60}, TXT_DISP_PATTERNS, B_PAT},
    {{250, 60, 210, 60}, TXT_DISP_SPEED, B_SPEED},
};

static ui_btn_t s_jbtns[4 * 2 + 4];
static int s_njbtns;

static const ui_btn_t k_anim_btns[] = {
    {{20, 262, 210, 44}, TXT_DISP_ANIM_OK, B_ANIM_OK},
    {{250, 262, 210, 44}, TXT_DISP_ANIM_BAD, B_ANIM_BAD},
};

/* The update-rate detail in two lines of 55 letters (440 px): it needs up to
 * ~70 with the numbers. The first line ends after the last "; " that fits,
 * else at the last space, else after 55 letters. */
static void draw_detail(const char *s)
{
    enum { COLS = 55 };
    char line[sizeof(((const test_result_t *)0)->detail)];
    size_t len = strlen(s), cut = len;
    if (utf8_count_cps(s) > COLS) {
        size_t i = 0, semi = 0, space = 0;
        for (int n = 0; i < len && n <= COLS; n++) {
            if (s[i] == ' ') {
                space = i;
                if (i > 0 && s[i - 1] == ';') semi = i;
            }
            if (n == COLS) break;
            uint32_t cp;
            int k = utf8_decode(s + i, len - i, &cp);
            i += k > 0 ? (size_t)k : 1u;
        }
        cut = semi ? semi : space ? space : i;
    }
    if (cut >= sizeof(line)) cut = sizeof(line) - 1;
    memcpy(line, s, cut);
    line[cut] = '\0';
    gfx_text(20, 250, line, C_DIM, C_BG, 1, 440);
    while (s[cut] == ' ') cut++;
    gfx_text(20, 268, s + cut, C_DIM, C_BG, 1, 440);
}

static void draw_menu(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_DISP_TITLE, true);
    ui_draw_btns(k_menu_btns, 2);
    gfx_text(20, 140, TXT_DISP_HELP1, C_FG, C_BG, 1, 0);
    gfx_text(20, 158, TXT_DISP_HELP2, C_FG, C_BG, 1, 0);
    gfx_text(20, 176, TXT_DISP_HELP3, C_FG, C_BG, 1, 0);
    const test_result_t *r = results_get(T_DISPLAY), *s = results_get(T_DISPLAY_SPEED);
    gfx_textf(20, 210, ui_status_color(r->st), C_BG, 1, 440, TXT_DISP_PAT_STATUS,
              results_status_text(r->st), r->reason);
    gfx_textf(20, 230, ui_status_color(s->st), C_BG, 1, 440, TXT_DISP_SPEED_STATUS,
              results_status_text(s->st), s->reason);
    draw_detail(s->detail);
}

static void pat_label(const char *s, uint16_t fg, uint16_t bg)
{
    gfx_text(LCD_W / 2 - gfx_text_width(s, 1) / 2, LCD_H / 2 - 8, s, fg, bg, 1, 0);
}

static void draw_pattern(int i)
{
    switch (i) {
    case 0: lcd_fill_screen(C_BLACK); break;
    case 1: lcd_fill_screen(C_WHITE); break;
    case 2: lcd_fill_rect_rgb(0, 0, LCD_W, LCD_H, 0xFC, 0, 0); break;
    case 3: lcd_fill_rect_rgb(0, 0, LCD_W, LCD_H, 0, 0xFC, 0); break;
    case 4: lcd_fill_rect_rgb(0, 0, LCD_W, LCD_H, 0, 0, 0xFC); break;
    case 5:
        for (int k = 0; k < 16; k++) {
            uint8_t v = (uint8_t)(k * 17);
            lcd_fill_rect_rgb(k * 30, 0, 30, LCD_H, v, v, v);
        }
        break;
    case 6:
        for (int x = 0; x < LCD_W; x++) {
            uint8_t v = (uint8_t)(x * 255 / (LCD_W - 1));
            lcd_fill_rect_rgb(x, 0, 1, 80, v, 0, 0);
            lcd_fill_rect_rgb(x, 80, 1, 80, 0, v, 0);
            lcd_fill_rect_rgb(x, 160, 1, 80, 0, 0, v);
            lcd_fill_rect_rgb(x, 240, 1, 80, v, v, v);
        }
        break;
    case 7: {
        static uint8_t row[LCD_W * 3];
        lcd_begin_window(0, 0, LCD_W, LCD_H);
        for (int y = 0; y < LCD_H; y++) {
            for (int x = 0; x < LCD_W; x++) {
                uint8_t v = ((x ^ y) & 1) ? 0xFC : 0;
                row[3 * x] = row[3 * x + 1] = row[3 * x + 2] = v;
            }
            lcd_push_bytes(row, sizeof(row));
        }
        lcd_end();
        break;
    }
    case 8:
        for (int y = 0; y < LCD_H; y += 16)
            for (int x = 0; x < LCD_W; x += 16)
                lcd_fill_rect(x, y, 16, 16, (((x ^ y) >> 4) & 1) ? C_WHITE : C_BLACK);
        break;
    case 9:
        lcd_fill_screen(C_BLACK);
        for (int x = 0; x < LCD_W; x += 40) gfx_vline(x, 0, LCD_H, C_DIM);
        for (int y = 0; y < LCD_H; y += 40) gfx_hline(0, y, LCD_W, C_DIM);
        gfx_vline(LCD_W - 1, 0, LCD_H, C_DIM);
        gfx_hline(0, LCD_H - 1, LCD_W, C_DIM);
        for (int x = 40; x < LCD_W; x += 80) gfx_textf(x + 2, 2, C_FG, C_BLACK, 1, 0, "%d", x);
        for (int y = 40; y < LCD_H; y += 40) gfx_textf(2, y + 2, C_FG, C_BLACK, 1, 0, "%d", y);
        break;
    case 10:
        lcd_fill_screen(C_BLACK);
        gfx_rect(0, 0, LCD_W, LCD_H, C_WHITE);
        gfx_rect(2, 2, LCD_W - 4, LCD_H - 4, C_RED);
        gfx_rect(4, 4, LCD_W - 8, LCD_H - 8, C_GREEN);
        gfx_text(8, 8, "(0,0)", C_WHITE, C_BLACK, 1, 0);
        gfx_text(LCD_W - 8 - 8 * 7, 8, "(479,0)", C_WHITE, C_BLACK, 1, 0);
        gfx_text(8, LCD_H - 24, "(0,319)", C_WHITE, C_BLACK, 1, 0);
        gfx_text(LCD_W - 8 - 8 * 9, LCD_H - 24, "(479,319)", C_WHITE, C_BLACK, 1, 0);
        pat_label(TXT_DISP_EDGES, C_FG, C_BLACK);
        break;
    case 11:
        lcd_fill_screen(C_BLACK);
        gfx_text(10, 10, TXT_DISP_FONT_SMALL, C_FG, C_BLACK, 1, 0);
        gfx_text(10, 30, "\xD0\x93\xD0\xB0\xD0\xBC\xD0\xB0\xD0\xBD\xD0\xB5\xD1\x86\xD1\x8C "
                         "\xD2\x90\xD2\x91 \xD0\x84\xD1\x94 \xD0\x86\xD1\x96 \xD0\x87\xD1\x97 "
                         "\xE2\x80\x99 \xE2\x84\x96 \xC2\xAB\xC2\xBB",
                 C_FG, C_BLACK, 1, 0);
        gfx_text(10, 56, TXT_DISP_FONT_LARGE, C_ACCENT, C_BLACK, 2, 0);
        gfx_text(10, 96, "x3: 480x320", C_WHITE, C_BLACK, 3, 0);
        gfx_text(10, 160, TXT_DISP_TOP, C_FG, C_BLACK, 1, 0);
        gfx_text(10, 180, TXT_DISP_LEFT_RIGHT, C_FG, C_BLACK, 1, 0);
        gfx_text(10, 296, TXT_DISP_BOTTOM, C_FG, C_BLACK, 1, 0);
        break;
    }
}

static void build_judge_btns(void)
{
    s_njbtns = 0;
    for (int q = 0; q < 4; q++) {
        int y = 40 + q * 46;
        s_jbtns[s_njbtns++] = (ui_btn_t){{330, (int16_t)y, 70, 38}, TXT_DISP_YES, B_J0Y + q};
        s_jbtns[s_njbtns++] = (ui_btn_t){{404, (int16_t)y, 70, 38}, TXT_DISP_NO, B_J0N + q};
    }
    s_jbtns[s_njbtns++] = (ui_btn_t){{200, 226, 50, 38}, "-", B_DMINUS};
    s_jbtns[s_njbtns++] = (ui_btn_t){{310, 226, 50, 38}, "+", B_DPLUS};
    s_jbtns[s_njbtns++] = (ui_btn_t){{366, 226, 108, 38}, TXT_DISP_NOT_INSPECTED, B_DNI};
    s_jbtns[s_njbtns++] = (ui_btn_t){{140, 272, 200, 42}, TXT_DISP_SAVE, B_SAVE};
}

static void draw_judge(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_DISP_JUDGE_TITLE, true);
    ui_draw_btns(s_jbtns, s_njbtns);
    for (int q = 0; q < 4; q++) {
        int y = 40 + q * 46;
        gfx_text(6, y + 2, k_q[q], C_FG, C_BG, 1, 320);
        const char *a = s_ans[q] < 0 ? "-" : s_ans[q] ? TXT_DISP_YES : TXT_DISP_NO;
        gfx_textf(6, y + 20, s_ans[q] < 0 ? C_GRAY : s_ans[q] ? C_GREEN : C_RED, C_BG, 1, 200,
                  TXT_DISP_ANSWER, a);
    }
    gfx_text(6, 236, TXT_DISP_DEAD, C_FG, C_BG, 1, 190);
    if (s_dead < 0) {
        gfx_text(254, 236, TXT_DISP_DEAD_NI, C_GRAY, C_BG, 1, 54);
    } else {
        gfx_textf(254, 236, C_ACCENT, C_BG, 1, 54, "%4d", s_dead);
    }
}

static void enter(void)
{
    if (s_state == S_PATTERN || s_state == S_JUDGE) {
        results_abandon(T_DISPLAY, app_uptime_ms(), TXT_DISP_EXITED);
    }
    s_state = S_MENU;
    draw_menu();
}

static void start_patterns(void)
{
    s_state = S_PATTERN;
    s_pat = 0;
    results_set(T_DISPLAY, TS_RUNNING, app_uptime_ms(), TXT_DISP_SHOWN);
    draw_pattern(s_pat);
}

static void start_speed(void)
{
    s_state = S_SPEED_FILL;
    s_fill_i = 0;
    s_fill_total_us = 0;
    adcs_get_stats(&s_adc0);
    results_set(T_DISPLAY_SPEED, TS_RUNNING, app_uptime_ms(), TXT_DISP_MEASURING);
}

static void tick(uint64_t now)
{
    if (s_state == S_MENU || s_state == S_JUDGE || s_state == S_SPEED_RESULT) {
        ui_header_clock(now);
    }
    if (s_state == S_SPEED_FILL) {
        /* one full-screen fill per tick: 10 fills, timed with time_us_64() */
        static const uint16_t cols[2] = {C_BLACK, C_WHITE};
        uint64_t t0 = time_us_64();
        lcd_fill_screen(cols[s_fill_i & 1]);
        s_fill_total_us += time_us_64() - t0;
        if (++s_fill_i >= 10) {
            s_fill_ms = (float)s_fill_total_us / 10000.0f;
            lcd_fill_screen(C_BG);
            s_state = S_SPEED_ANIM;
            s_frames = 0;
            s_bx = 10; s_by = 40; s_vx = 7; s_vy = 5;
            s_anim_max_frame_us = 0;
            s_anim_t0 = time_us_64();
            s_anim_end = s_anim_t0 + 5000000u;
            gfx_text(8, 8, TXT_DISP_ANIM_HINT, C_FG, C_BG, 1, 0);
            app_loop_stats_reset_max();
        }
        return;
    }
    if (s_state == S_SPEED_ANIM) {
        uint64_t t0 = time_us_64();
        /* erase only the uncovered strips of the previous box (partial update) */
        int nx = s_bx + s_vx, ny = s_by + s_vy;
        if (nx < 0 || nx + 64 > LCD_W) { s_vx = -s_vx; nx = s_bx + s_vx; }
        if (ny < 30 || ny + 64 > LCD_H) { s_vy = -s_vy; ny = s_by + s_vy; }
        if (nx > s_bx) lcd_fill_rect(s_bx, s_by, nx - s_bx, 64, C_BG);
        else lcd_fill_rect(nx + 64, s_by, s_bx - nx, 64, C_BG);
        if (ny > s_by) lcd_fill_rect(s_bx, s_by, 64, ny - s_by, C_BG);
        else lcd_fill_rect(s_bx, ny + 64, 64, s_by - ny, C_BG);
        lcd_fill_rect(nx, ny, 64, 64, (s_frames & 16) ? C_ACCENT : C_FG);
        s_bx = nx;
        s_by = ny;
        s_frames++;
        uint32_t ft = (uint32_t)(time_us_64() - t0);
        if (ft > s_anim_max_frame_us) s_anim_max_frame_us = ft;
        if (time_us_64() >= s_anim_end) {
            s_anim_fps = (float)s_frames * 1e6f / (float)(time_us_64() - s_anim_t0);
            adcs_get_stats(&s_adc1);
            s_state = S_SPEED_RESULT;
            const loop_stats_t *ls = app_loop_stats();
            lcd_fill_screen(C_BG);
            ui_header(TXT_DISP_SPEED_TITLE, true);
            uint32_t hz = lcd_spi_hz();
            if (s_fill_ms <= 0.001f) s_fill_ms = 0.001f; /* guard (timer resolution) */
            float mbs = 460800.0f / (s_fill_ms * 1000.0f);
            gfx_textf(8, 40, C_FG, C_BG, 1, 0, TXT_DISP_SPI_CLOCK,
                      (unsigned long)(hz / 1000000u), (unsigned long)(hz % 1000000u / 10000u));
            gfx_textf(8, 60, C_FG, C_BG, 1, 0, TXT_DISP_FILL,
                      (double)s_fill_ms, (double)(1000.0f / s_fill_ms), (double)mbs);
            gfx_text(8, 80, TXT_DISP_FILL_HOW, C_FG, C_BG, 1, 0);
            gfx_textf(8, 100, C_FG, C_BG, 1, 0, TXT_DISP_ANIM,
                      (double)s_anim_fps, (unsigned long)s_anim_max_frame_us);
            gfx_text(8, 120, TXT_DISP_ANIM_HOW, C_FG, C_BG, 1, 0);
            gfx_textf(8, 140, C_FG, C_BG, 1, 0, TXT_DISP_LOOP,
                      (unsigned long)ls->max_loop_us);
            gfx_textf(8, 160, C_FG, C_BG, 1, 0, TXT_DISP_ADC,
                      (unsigned long)(s_adc1.late - s_adc0.late),
                      (unsigned long)(s_adc1.dropped - s_adc0.dropped));
            gfx_text(8, 200, TXT_DISP_ASK1, C_ACCENT, C_BG, 1, 0);
            gfx_text(8, 218, TXT_DISP_ASK2, C_ACCENT, C_BG, 1, 0);
            ui_draw_btns(k_anim_btns, 2);
        }
    }
}

static void touch(const touch_ev_t *ev)
{
    if (s_state == S_PATTERN) {
        if (ev->type != TE_UP) return;
        if (ev->hold_ms >= 1500) {
            enter();
            return;
        }
        if (ev->x < LCD_W / 3) {
            if (s_pat > 0) s_pat--;
            draw_pattern(s_pat);
        } else if (++s_pat >= NPAT) {
            memset(s_ans, -1, sizeof(s_ans));
            build_judge_btns();
            s_state = S_JUDGE;
            draw_judge();
        } else {
            draw_pattern(s_pat);
        }
        return;
    }
    if (s_state == S_SPEED_FILL || s_state == S_SPEED_ANIM) {
        return; /* measurement in progress (finishes within ~6 s) */
    }
    if (ui_back_pressed(ev)) {
        if (s_state == S_MENU) ui_goto(&page_menu);
        else enter();
        return;
    }
    if (s_state == S_MENU) {
        int id = ui_btn_event(k_menu_btns, 2, ev);
        if (id == B_PAT) start_patterns();
        else if (id == B_SPEED) start_speed();
        return;
    }
    if (s_state == S_SPEED_RESULT) {
        int id = ui_btn_event(k_anim_btns, 2, ev);
        if (id < 0) return;
        bool ok = (id == B_ANIM_OK);
        results_set(T_DISPLAY_SPEED, ok ? TS_PASS : TS_FAIL, app_uptime_ms(),
                    ok ? TXT_DISP_CLEAN : TXT_DISP_ARTEFACTS);
        results_detail(T_DISPLAY_SPEED, TXT_DISP_SPEED_DETAIL,
                       (double)s_fill_ms, (unsigned long)lcd_spi_hz(), (double)s_anim_fps,
                       (unsigned long)app_loop_stats()->max_loop_us);
        enter();
        return;
    }
    if (s_state == S_JUDGE) {
        int id = ui_btn_event(s_jbtns, s_njbtns, ev);
        if (id < 0) return;
        if (id >= B_J0Y && id < B_J0Y + 4) s_ans[id - B_J0Y] = 1;
        else if (id >= B_J0N && id < B_J0N + 4) s_ans[id - B_J0N] = 0;
        else if (id == B_DMINUS) s_dead = s_dead > 0 ? s_dead - 1 : 0;
        else if (id == B_DPLUS) s_dead = s_dead < 0 ? 1 : s_dead + 1;
        else if (id == B_DNI) s_dead = -1;
        else if (id == B_SAVE) {
            bool answered = true, all_yes = true;
            for (int q = 0; q < 4; q++) {
                if (s_ans[q] < 0) answered = false;
                if (s_ans[q] != 1) all_yes = false;
            }
            if (!answered) {
                ui_footer(TXT_DISP_ANSWER_ALL, C_ACCENT);
                return;
            }
            results_set(T_DISPLAY, all_yes ? TS_PASS : TS_FAIL, app_uptime_ms(),
                        all_yes ? TXT_DISP_ALL_OK : TXT_DISP_DEFECT);
            if (s_dead < 0) {
                results_detail(T_DISPLAY, TXT_DISP_DETAIL_NI, s_ans[0], s_ans[1], s_ans[2],
                               s_ans[3]);
            } else {
                results_detail(T_DISPLAY, TXT_DISP_DETAIL_DEAD, s_ans[0], s_ans[1], s_ans[2],
                               s_ans[3], s_dead);
            }
            enter();
            return;
        }
        draw_judge();
    }
}

static void leave(void)
{
    results_abandon(T_DISPLAY, app_uptime_ms(), TXT_DISP_LEFT);
    results_abandon(T_DISPLAY_SPEED, app_uptime_ms(), TXT_DISP_LEFT);
}

const page_t page_display = {"display", enter, leave, tick, touch};
