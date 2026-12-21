/*
 * 6 MODE BUTTON: finds the GPIO of the button that switches modes. The user
 * presses it, the page shows which pin changed and offers to save it. Until a
 * pin is saved, a press on any candidate pin switches the mode.
 */
#include <stdio.h>
#include "board.h"
#include "core/results.h"
#include "core/utf8.h"
#include "hal/mode_button.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "ui/app.h"

static int s_found;
static uint32_t s_t, s_sum;
static char s_label[48], s_note[128]; /* UTF-8: 2 bytes a Cyrillic letter */

enum { B_SAVE = 1, B_FORGET };
static ui_btn_t s_btns[] = {
    {{4, 280, 232, 36}, s_label, B_SAVE},
    {{244, 280, 232, 36}, TXT_MBTN_AGAIN, B_FORGET},
};

/* the state column: as wide as the widest state name, and one space */
static int state_cols(void)
{
    int w = 0;
    for (int c = BPC_UNKNOWN; c <= BPC_HIGH; c++) {
        int n = (int)utf8_count_cps(bp_class_text((bp_class_t)c));
        if (n > w) w = n;
    }
    return w + 1;
}

static void draw(void)
{
    const bprobe_t *b = mbtn_probe();
    if (s_found >= 0) {
        snprintf(s_label, sizeof(s_label), s_found == g_set.btn_pin ? TXT_MBTN_SAVED_PIN : TXT_MBTN_SAVE_PIN,
                 s_found);
        gfx_textf(8, 60, C_GREEN, C_BG, 2, 464, TXT_MBTN_ON, s_found);
    } else {
        snprintf(s_label, sizeof(s_label), "%s", TXT_MBTN_SAVE);
        gfx_text(8, 60, TXT_MBTN_PRESS, C_ACCENT, C_BG, 2, 464);
    }
    int cols = state_cols();
    for (int i = 0; i < b->n; i++) {
        const bp_pin_t *p = &b->p[i];
        int x = 8 + (i / 5) * 236, y = 124 + (i % 5) * 20;
        char st[32];
        utf8_pad(st, sizeof(st), bp_class_text(p->cls), cols);
        gfx_textf(x, y, p->down ? C_ACCENT : p->presses ? C_FG : C_DIM, C_BG, 1, 228, TXT_MBTN_PIN, p->gpio, st,
                  (unsigned long)p->presses);
    }
    gfx_text(8, 232, s_note, C_FG, C_BG, 1, 464);
}

static void enter(void)
{
    s_found = g_set.btn_pin != MBS_BTN_AUTO ? g_set.btn_pin : mbtn_last_pin();
    s_note[0] = '\0';
    lcd_fill_screen(C_BG);
    mb_header(TXT_MBTN_TITLE);
    gfx_text(8, 38, TXT_MBTN_ABOUT, C_DIM, C_BG, 1, 0);
    gfx_text(8, 104, TXT_MBTN_LEGEND, C_DIM, C_BG, 1, 0);
    gfx_text(8, 254, TXT_MBTN_ONLY_J2, C_DIM, C_BG, 1, 0);
    draw();
    ui_draw_btns(s_btns, 2);
    s_sum = 0xFFFFFFFFu;
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    const bprobe_t *b = mbtn_probe();
    uint32_t sum = 0;
    for (int i = 0; i < b->n; i++) sum = sum * 7u + b->p[i].presses * 2u + b->p[i].down;
    if (sum == s_sum && mb_ms() - s_t < 500) return;
    bool press = sum != s_sum && s_sum != 0xFFFFFFFFu;
    s_sum = sum;
    s_t = mb_ms();
    if (press && mbtn_last_pin() >= 0) {
        bool is_new = s_found != mbtn_last_pin();
        s_found = mbtn_last_pin();
        for (int i = 0; i < b->n; i++)
            if (b->p[i].gpio == s_found && b->p[i].down) {
                beep(2000, 40);
                printf("[button] GP%d pressed: %s -> %s\n", s_found, bp_class_name(b->p[i].idle),
                       bp_class_name(b->p[i].cls));
            }
        if (is_new) {
            draw();
            ui_draw_btn(&s_btns[0], false);
        }
    }
    draw();
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(s_btns, 2, ev);
    if (id == B_SAVE && s_found >= 0) {
        g_set.btn_pin = (uint8_t)s_found;
        mbtn_init(g_set.btn_pin);
        persist_status_t st = mb_save_settings();
        snprintf(s_note, sizeof(s_note), st == PERSIST_OK ? TXT_MBTN_NOTE_SAVED : TXT_MBTN_NOTE_FAIL, s_found);
        results_set(T_DIGITAL_BTN, st == PERSIST_OK ? TS_PASS : TS_FAIL, app_uptime_ms(), TXT_MBTN_RESULT, s_found);
        s_sum = 0xFFFFFFFFu;
        draw();
        ui_draw_btn(&s_btns[0], false);
    } else if (id == B_FORGET) { /* in RAM only, until SAVE */
        g_set.btn_pin = MBS_BTN_AUTO;
        mbtn_init(MBS_BTN_AUTO);
        s_found = -1;
        s_note[0] = '\0';
        s_sum = 0xFFFFFFFFu;
        lcd_fill_rect(0, 120, LCD_W, 130, C_BG);
        draw();
        ui_draw_btn(&s_btns[0], false);
    }
}

const page_t page_buttons = {"buttons", enter, NULL, tick, touch};
