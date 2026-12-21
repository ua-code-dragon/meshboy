/* Configuration mode: the tests and settings of the diagnostic firmware (same
 * numbers) plus the settings of the communicator. */
#include <stdio.h>
#include "board.h"
#include "core/results.h"
#include "hal/link_uart.h"
#include "hal/mode_button.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/touch_input.h"

#define NITEMS 12
#define TW 154
#define TH 63
#define TX(i) (4 + ((i) % 3) * 159)
#define TY(i) (36 + ((i) / 3) * 66)
static const struct {
    const char *label;
    const page_t *page;
    int8_t tests[4];
} k_items[NITEMS] = {
    {TXT_MBM_STATUS, &page_status, {T_BACKLIGHT, T_BUZZER, T_RESET, -1}},
    {TXT_MENU_DISPLAY, &page_display, {T_DISPLAY, T_DISPLAY_SPEED, -1, -1}},
    {TXT_MENU_TOUCH, &page_touch, {T_TOUCH_CAL, T_TOUCH_VERIFY, T_TOUCH_TRACE, -1}},
    {TXT_MENU_KEYBOARD, &page_keyboard, {T_KEYBOARD, -1, -1, -1}},
    {TXT_MENU_SD, &page_sd, {T_SD, -1, -1, -1}},
    {TXT_MBM_BUTTON, &page_buttons, {-1, -1, -1, -1}},
    {TXT_MENU_ADKEY, &page_adkey, {T_ADKEY_CAL, T_ADKEY_VALID, T_ADKEY_INTERF, T_ADKEY_REPEAT}},
    {TXT_MENU_SOAK, &page_soak, {T_SOAK, -1, -1, -1}},
    {TXT_MENU_RESULTS, &page_results, {-1, -1, -1, -1}},
    {TXT_MBM_COMM, &page_comm, {-1, -1, -1, -1}},
    {TXT_MBM_LINK, &page_link, {-1, -1, -1, -1}},
    {TXT_MBM_WIRING, &page_wiring, {-1, -1, -1, -1}},
};
static ui_btn_t s_btns[NITEMS];
static uint32_t s_t;

static void summary(int i, char *out, size_t cap, uint16_t *c)
{
    const page_t *p = k_items[i].page;
    *c = C_DIM;
    if (p == &page_buttons) {
        if (g_set.btn_pin != MBS_BTN_AUTO) snprintf(out, cap, "GP%u", g_set.btn_pin);
        else if (mbtn_last_pin() >= 0) snprintf(out, cap, TXT_MBM_BTN_FOUND, mbtn_last_pin());
        else snprintf(out, cap, "%s", TXT_MBM_BTN_UNKNOWN);
        if (g_set.btn_pin == MBS_BTN_AUTO) *c = C_ACCENT;
        return;
    }
    if (p == &page_comm) {
        snprintf(out, cap, "%s", g_set.nick_set ? g_set.nick : TXT_MBM_NICK_UNSET);
        if (!g_set.nick_set) *c = C_ACCENT;
        return;
    }
    if (p == &page_link) {
        bool ok = mtc_ready(&g_comm.mt);
        snprintf(out, cap, "%s", ok ? TXT_MBM_CONNECTED : link_present() ? TXT_MBM_CONNECTING : TXT_MB_NO_RADIO);
        *c = ok ? C_GREEN : C_ORANGE;
        return;
    }
    if (p == &page_wiring) {
        snprintf(out, cap, "%s", TXT_MBM_WIRING_HINT);
        return;
    }
    if (p == &page_adkey && !adk_rt_ready()) {
        snprintf(out, cap, "%s", TXT_MBM_NOT_CAL);
        *c = C_ORANGE;
        return;
    }
    int pass = 0, fail = 0, run = 0, blocked = 0, total = 0;
    for (int k = 0; k < 4 && k_items[i].tests[k] >= 0; k++, total++) {
        test_status_t st = results_get((test_id_t)k_items[i].tests[k])->st;
        pass += st == TS_PASS;
        fail += st == TS_FAIL;
        run += st == TS_RUNNING;
        blocked += st == TS_BLOCKED || st == TS_SKIPPED;
    }
    if (total == 0) {
        int p1, f, b, n;
        results_counts(&p1, &f, &b, &n);
        snprintf(out, cap, TXT_MENU_COUNTS, p1, f, b, n);
        if (f) *c = C_RED;
    } else if (fail) { snprintf(out, cap, "%s", TXT_ST_FAIL); *c = C_RED; }
    else if (run) { snprintf(out, cap, "%s", TXT_ST_RUNNING); *c = C_YELLOW; }
    else if (pass == total) { snprintf(out, cap, "%s", TXT_ST_PASS); *c = C_GREEN; }
    else if (pass) { snprintf(out, cap, TXT_MENU_PASS_OF, pass, total); *c = C_YELLOW; }
    else if (blocked == total) { snprintf(out, cap, "%s", TXT_ST_BLOCKED); *c = C_ORANGE; }
    else snprintf(out, cap, "%s", TXT_MBM_NOT_RUN);
}

static void draw_summaries(void)
{
    for (int i = 0; i < NITEMS; i++) {
        char s[48]; /* UTF-8: 2 bytes a Cyrillic letter */
        uint16_t c;
        summary(i, s, sizeof(s), &c);
        gfx_text(TX(i) + 6, TY(i) + TH - FONT_H - 4, s, c, C_PANEL, 1, TW - 12);
    }
}

void page_menu_header(void)
{
    mb_tabs();
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    page_menu_header();
    for (int i = 0; i < NITEMS; i++)
        s_btns[i] = (ui_btn_t){{(int16_t)TX(i), (int16_t)TY(i), TW, TH}, k_items[i].label, i};
    ui_draw_btns(s_btns, NITEMS);
    draw_summaries();
    tin_cal_state_t st = tin_cal_state();
    if (st == TIN_CAL_FALLBACK_MISSING || st == TIN_CAL_FALLBACK_CORRUPT)
        ui_footer(TXT_MBM_TOUCH_UNCAL, C_ACCENT);
    else
        ui_footer(app_build_id(), C_DIM);
    s_t = mb_ms();
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (mb_ms() - s_t > 1000 && !tin_pressed()) {
        s_t = mb_ms();
        draw_summaries();
    }
}

static void touch(const touch_ev_t *ev)
{
    int tab = mb_tabs_touch(ev);
    if (tab >= 0) {
        mode_open((mb_mode_t)tab);
        return;
    }
    int id = ui_btn_event(s_btns, NITEMS, ev);
    if (id >= 0) ui_goto(k_items[id].page);
    else if (ev->type == TE_UP) draw_summaries();
}

const page_t page_menu = {"menu", enter, NULL, tick, touch};
