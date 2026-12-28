/*
 * 6 BUTTONS: shows the three buttons live, to check their wiring. On this page
 * they only count. A button on the wrong contact shows up as another free pin
 * at GND.
 */
#include <stdio.h>
#include "board.h"
#include "config.h"
#include "core/results.h"
#include "hal/buttons.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "ui/app.h"

static const struct {
    const char *name, *use;
    uint8_t contact; /* of header J2 */
} k_rows[BTN_COUNT] = {
    {"A", TXT_MBTN_USE_A, 7}, /* these two after the function in the games */
    {"B", TXT_MBTN_USE_B, 8},
    {TXT_MBTN_MODE, TXT_MBTN_USE_MODE, 9},
};
static const uint8_t k_free[] = CFG_FREE_PINS;

#define RY(i) (60 + (i) * 52)
static uint32_t s_base[BTN_COUNT], s_seen[BTN_COUNT];
static bool s_down[BTN_COUNT];
static int s_stray; /* free pin at GND, -1 = none */
static uint32_t s_t;

enum { B_ZERO = 1, B_OK };
static const ui_btn_t k_btns[] = {
    {{4, 280, 232, 36}, TXT_MBTN_ZERO, B_ZERO},
    {{244, 280, 232, 36}, TXT_MBTN_OK, B_OK},
};

static uint32_t count(int i)
{
    return button_presses((btn_id_t)i) - s_base[i];
}

static void draw_row(int i)
{
    s_down[i] = button_down((btn_id_t)i);
    s_seen[i] = button_presses((btn_id_t)i);
    gfx_text(300, RY(i) + 5, s_down[i] ? TXT_MBTN_DOWN : TXT_MBTN_UP, s_down[i] ? C_ACCENT : C_DIM, C_BG, 1, 168);
    gfx_textf(300, RY(i) + 25, count(i) ? C_GREEN : C_FG, C_BG, 1, 168, TXT_MBTN_PRESSES, (unsigned long)count(i));
}

static void draw_stray(void)
{
    if (s_stray >= 0) gfx_textf(8, 220, C_ORANGE, C_BG, 1, 464, TXT_MBTN_STRAY, s_stray);
    else gfx_text(8, 220, TXT_MBTN_HELP, C_DIM, C_BG, 1, 464);
}

static void draw_note(const char *s, uint16_t color)
{
    gfx_text(8, 246, s, color, C_BG, 1, 464);
}

static int find_stray(void)
{
    for (unsigned i = 0; i < sizeof(k_free); i++)
        if (pin_probe(k_free[i]) == PIN_GND) return k_free[i];
    return -1;
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    mb_header(TXT_MBTN_TITLE);
    gfx_text(8, 38, TXT_MBTN_ABOUT, C_DIM, C_BG, 1, 0);
    for (int i = 0; i < BTN_COUNT; i++) {
        gfx_rect(4, RY(i), LCD_W - 8, 48, C_DIM);
        gfx_text(12, RY(i) + 8, k_rows[i].name, C_FG, C_BG, 2, 0);
        gfx_textf(108, RY(i) + 5, C_FG, C_BG, 1, 188, TXT_MBTN_PIN, button_pin((btn_id_t)i), k_rows[i].contact);
        if (i == BTN_MODE) gfx_text(108, RY(i) + 25, k_rows[i].use, C_DIM, C_BG, 1, 188);
        else gfx_textf(108, RY(i) + 25, C_DIM, C_BG, 1, 188, "%s, %s",
                       keys_func_text(keymap_func_of(keys_map(), i == BTN_A ? KI_A : KI_B)), k_rows[i].use);
        s_base[i] = button_presses((btn_id_t)i);
        draw_row(i);
    }
    s_stray = find_stray();
    draw_stray();
    ui_draw_btns(k_btns, 2);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    for (int i = 0; i < BTN_COUNT; i++) {
        btn_id_t b = (btn_id_t)i;
        if (button_presses(b) == s_seen[i] && button_down(b) == s_down[i]) continue;
        if (button_presses(b) != s_seen[i]) {
            beep(1200 + 400 * i, 40);
            printf("[button] %s (GP%u) pressed\n", button_name(b), button_pin(b));
            draw_note("", C_FG);
        }
        draw_row(i);
    }
    if (mb_ms() - s_t < 100) return;
    s_t = mb_ms();
    int stray = find_stray();
    if (stray == s_stray) return;
    s_stray = stray;
    draw_stray();
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_btns, 2, ev);
    if (id == B_ZERO) {
        for (int i = 0; i < BTN_COUNT; i++) {
            s_base[i] = button_presses((btn_id_t)i);
            draw_row(i);
        }
        draw_note("", C_FG);
    } else if (id == B_OK) {
        if (!count(BTN_A) || !count(BTN_B) || !count(BTN_MODE)) {
            draw_note(TXT_MBTN_FIRST, C_ORANGE);
            return;
        }
        results_set(T_DIGITAL_BTN, TS_PASS, app_uptime_ms(), TXT_MBTN_RESULT, (unsigned long)count(BTN_A),
                    (unsigned long)count(BTN_B), (unsigned long)count(BTN_MODE));
        draw_note(TXT_MBTN_PASSED, C_GREEN);
    }
}

const page_t page_buttons = {"buttons", enter, NULL, tick, touch};
