#include <stdio.h>
#include "app.h"
#include "board.h"
#include "build_info.h"
#include "config.h"
#include "lang/lang.h"
#include "page_adkey.h"
#include "page_game.h"
#include "touch_input.h"
#include "pico/stdlib.h"
#include "ui.h"

#define NITEMS 9
static const ui_btn_t k_items[NITEMS] = {
    {{4, 36, 154, 84}, TXT_MENU_STATUS, 0},
    {{163, 36, 154, 84}, TXT_MENU_DISPLAY, 1},
    {{322, 36, 154, 84}, TXT_MENU_TOUCH, 2},
    {{4, 124, 154, 84}, TXT_MENU_KEYBOARD, 3},
    {{163, 124, 154, 84}, TXT_MENU_SD, 4},
    {{322, 124, 154, 84}, TXT_MENU_GAME, 5},
    {{4, 212, 154, 84}, TXT_MENU_ADKEY, 6},
    {{163, 212, 154, 84}, TXT_MENU_SOAK, 7},
    {{322, 212, 154, 84}, TXT_MENU_RESULTS, 8},
};

static const page_t *const k_target[NITEMS] = {
    &page_status, &page_display, &page_touch, &page_keyboard, &page_sd,
    &page_game, &page_adkey, &page_soak, &page_results,
};

/* tests summarised under each menu item */
static const int8_t k_tests[NITEMS][4] = {
    {T_BACKLIGHT, T_BUZZER, T_RESET, -1},
    {T_DISPLAY, T_DISPLAY_SPEED, -1, -1},
    {T_TOUCH_CAL, T_TOUCH_VERIFY, T_TOUCH_TRACE, -1},
    {T_KEYBOARD, -1, -1, -1},
    {T_SD, -1, -1, -1},
    {-1, -1, -1, -1}, /* game: own summary */
    {T_ADKEY_CAL, T_ADKEY_VALID, T_ADKEY_INTERF, T_ADKEY_REPEAT},
    {T_SOAK, -1, -1, -1},
    {-1, -1, -1, -1},
};

static void summary(int item, char *out, size_t cap, uint16_t *color)
{
    if (k_target[item] == &page_game) {
        if (adk_rt_ready()) {
            snprintf(out, cap, TXT_MENU_HISCORE, (unsigned long)page_game_hiscore());
            *color = C_DIM;
        } else {
            snprintf(out, cap, "%s", TXT_MENU_NEEDS_ADKEY);
            *color = C_ORANGE;
        }
        return;
    }
    int pass = 0, fail = 0, run = 0, blocked = 0, total = 0;
    for (int k = 0; k < 4 && k_tests[item][k] >= 0; k++) {
        test_status_t st = results_get((test_id_t)k_tests[item][k])->st;
        total++;
        if (st == TS_PASS) pass++;
        else if (st == TS_FAIL) fail++;
        else if (st == TS_RUNNING) run++;
        else if (st == TS_BLOCKED || st == TS_SKIPPED) blocked++;
    }
    if (total == 0) {
        int p, f, b, n;
        results_counts(&p, &f, &b, &n);
        snprintf(out, cap, TXT_MENU_COUNTS, p, f, b, n);
        *color = f ? C_RED : C_DIM;
        return;
    }
    if (fail) { snprintf(out, cap, "%s", TXT_ST_FAIL); *color = C_RED; }
    else if (run) { snprintf(out, cap, "%s", TXT_ST_RUNNING); *color = C_YELLOW; }
    else if (pass == total) { snprintf(out, cap, "%s", TXT_ST_PASS); *color = C_GREEN; }
    else if (blocked == total) { snprintf(out, cap, "%s", TXT_ST_BLOCKED); *color = C_ORANGE; }
    else if (pass) { snprintf(out, cap, TXT_MENU_PASS_OF, pass, total); *color = C_YELLOW; }
    else { snprintf(out, cap, "%s", TXT_ST_NOT_RUN); *color = C_GRAY; }
}

static void draw_status_lines(void)
{
    for (int i = 0; i < NITEMS; i++) {
        char s[48]; /* UTF-8: 2 bytes a Cyrillic letter */
        uint16_t c;
        summary(i, s, sizeof(s), &c);
        const rect_t *r = &k_items[i].r;
        gfx_text(r->x + 6, r->y + r->h - FONT_H - 6, s, c, C_PANEL, 1, r->w - 12);
    }
}

static void footer(void)
{
    tin_cal_state_t st = tin_cal_state();
    if (st == TIN_CAL_FALLBACK_MISSING || st == TIN_CAL_FALLBACK_CORRUPT) {
        ui_footer(TXT_MENU_TOUCH_UNCAL, C_ACCENT);
    } else {
        ui_footer(app_build_id(), C_DIM);
    }
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    /* 48 chars = 384 px: ends at x=392, clear of the uptime clock at x=396.
     * The version is in the build ID in the footer. */
    ui_header(FW_NAME TXT_MENU_TITLE, false);
    ui_draw_btns(k_items, NITEMS);
    draw_status_lines();
    footer();
}

static void tick(uint64_t now)
{
    ui_header_clock(now);
}

static void touch(const touch_ev_t *ev)
{
    int id = ui_btn_event(k_items, NITEMS, ev);
    if (id >= 0) {
        ui_goto(k_target[id]);
        return;
    }
    if (ev->type == TE_UP) {
        draw_status_lines();
    }
}

const page_t page_menu = {"menu", enter, NULL, tick, touch};
