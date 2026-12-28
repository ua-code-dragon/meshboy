/*
 * Optional digital buttons. Disabled (BLOCKED) unless CFG_DIGITAL_BUTTONS
 * lists approved pins. Pins are never scanned or driven blindly: only listed
 * pins are configured, as inputs with pull-up (buttons switch to GND).
 */
#include <stdio.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "core/debounce.h"
#include "hardware/gpio.h"
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "ui.h"

#if CFG_DIGITAL_BUTTON_COUNT > 0
static const uint8_t k_pins[CFG_DIGITAL_BUTTON_COUNT] = CFG_DIGITAL_BUTTONS;
static dbtn_t s_btn[CFG_DIGITAL_BUTTON_COUNT];
static bool s_init;
static uint32_t s_debounce_ms = CFG_DBTN_DEBOUNCE_MS;
static uint64_t s_next_draw;

static bool pin_allowed(uint8_t p)
{
    return p == 2 || p == 3 || p == 6 || p == 7 || p == 19; /* audited J2-only pins */
}

enum { B_DMINUS, B_DPLUS, B_RESET, B_OK, B_BAD };
static const ui_btn_t k_btns[] = {
    {{4, 34, 60, 36}, TXT_BTN_DB_MINUS, B_DMINUS},
    {{68, 34, 60, 36}, TXT_BTN_DB_PLUS, B_DPLUS},
    {{132, 34, 110, 36}, TXT_BTN_RESET, B_RESET},
    {{246, 34, 112, 36}, TXT_BTN_OK, B_OK},
    {{362, 34, 114, 36}, TXT_BTN_BAD, B_BAD},
};

static void init_buttons(void)
{
    for (int i = 0; i < CFG_DIGITAL_BUTTON_COUNT; i++) {
        if (!pin_allowed(k_pins[i])) continue;
        gpio_init(k_pins[i]);
        gpio_set_dir(k_pins[i], GPIO_IN);
        gpio_pull_up(k_pins[i]);
        dbtn_init(&s_btn[i], s_debounce_ms, CFG_DBTN_REPEAT_DELAY_MS, CFG_DBTN_REPEAT_MS);
    }
    s_init = true;
}

static void draw(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_BTN_TITLE, true);
    ui_draw_btns(k_btns, 5);
    gfx_textf(6, 76, C_DIM, C_BG, 1, 468, TXT_BTN_SETTINGS,
              (unsigned long)s_debounce_ms, CFG_DBTN_REPEAT_DELAY_MS, CFG_DBTN_REPEAT_MS,
              CFG_DBTN_TARGET_PRESSES);
    gfx_text(6, 96, TXT_BTN_COLUMNS, C_ACCENT, C_BG, 1, 468);
}

static void enter(void)
{
    if (!s_init) init_buttons();
    draw();
}

static void tick(uint64_t now)
{
    for (int i = 0; i < CFG_DIGITAL_BUTTON_COUNT; i++) {
        if (!pin_allowed(k_pins[i])) continue;
        dbtn_update(&s_btn[i], !gpio_get(k_pins[i]), now);
    }
    ui_header_clock(now);
    if (now < s_next_draw) return;
    s_next_draw = now + 100000u;
    for (int i = 0; i < CFG_DIGITAL_BUTTON_COUNT; i++) {
        dbtn_t *b = &s_btn[i];
        if (!pin_allowed(k_pins[i])) {
            gfx_textf(6, 116 + i * 18, C_RED, C_BG, 1, 468, TXT_BTN_NOT_AUDITED, k_pins[i]);
            continue;
        }
        gfx_textf(6, 116 + i * 18, b->stable ? C_ACCENT : C_FG, C_BG, 1, 468,
                  "GP%-2u  %u   %u  %4lu %4lu %4lu %5lu %5lu %5lu %5lu", k_pins[i], b->raw, b->stable,
                  (unsigned long)b->presses, (unsigned long)b->releases, (unsigned long)b->repeats,
                  (unsigned long)dbtn_hold_ms(b, now), (unsigned long)b->last_hold_ms,
                  (unsigned long)b->max_hold_ms, (unsigned long)b->raw_edges);
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_btns, 5, ev);
    switch (id) {
    case B_DMINUS:
    case B_DPLUS:
        if (id == B_DMINUS && s_debounce_ms > 5) s_debounce_ms -= 5;
        if (id == B_DPLUS && s_debounce_ms < 100) s_debounce_ms += 5;
        init_buttons();
        draw();
        break;
    case B_RESET:
        init_buttons();
        draw();
        break;
    case B_OK:
    case B_BAD: {
        char det[100];
        int len = 0;
        for (int i = 0; i < CFG_DIGITAL_BUTTON_COUNT && len < (int)sizeof(det) - 20; i++) {
            len += snprintf(det + len, sizeof(det) - len, "GP%u:%lu/%d ", k_pins[i],
                            (unsigned long)s_btn[i].presses, CFG_DBTN_TARGET_PRESSES);
        }
        results_set(T_DIGITAL_BTN, id == B_OK ? TS_PASS : TS_FAIL, app_uptime_ms(),
                    TXT_BTN_OPERATOR, id == B_OK ? TXT_BTN_MATCH : TXT_BTN_MISMATCH);
        results_detail(T_DIGITAL_BTN, TXT_BTN_DETAIL, det, (unsigned long)s_debounce_ms);
        draw();
        break;
    }
    }
}
#else
static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_BTN_TITLE, true);
    gfx_text(10, 50, TXT_BTN_BLOCKED, C_ORANGE, C_BG, 1, 0);
    gfx_text(10, 80, TXT_BTN_PINS1, C_FG, C_BG, 1, 0);
    gfx_text(10, 98, TXT_BTN_PINS2, C_FG, C_BG, 1, 0);
    gfx_text(10, 128, TXT_BTN_ENABLE1, C_FG, C_BG, 1, 0);
    gfx_text(10, 146, TXT_BTN_ENABLE2, C_FG, C_BG, 1, 0);
    gfx_text(10, 164, TXT_BTN_ENABLE3, C_FG, C_BG, 1, 0);
    results_set(T_DIGITAL_BTN, TS_BLOCKED, app_uptime_ms(), "%s", TXT_BTN_NONE);
}

static void tick(uint64_t now)
{
    ui_header_clock(now);
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
    }
}
#endif

const page_t page_buttons = {"buttons", enter, NULL, tick, touch};
