#include "pico/stdlib.h"
#include "ui.h"
#include <stdio.h>
#include "board.h"
#include "lang/lang.h"

static const page_t *s_page;
static const ui_btn_t *s_pressed;
static const rect_t k_back = {0, 0, 84, HEADER_H};
static bool s_header_back;
static bool s_back_down;
static uint32_t s_last_clock_s = 0xFFFFFFFFu;

void ui_goto(const page_t *p)
{
    if (s_page && s_page->leave) {
        s_page->leave();
    }
    s_pressed = NULL;
    s_back_down = false;
    s_page = p;
    s_last_clock_s = 0xFFFFFFFFu;
    if (s_page && s_page->enter) {
        s_page->enter();
    }
}

const page_t *ui_current(void)
{
    return s_page;
}

void ui_redraw(void)
{
    if (s_page && s_page->enter) {
        s_pressed = NULL;
        s_page->enter();
    }
}

void ui_dispatch_touch(const touch_ev_t *ev)
{
    if (s_page && s_page->touch) {
        s_page->touch(ev);
    }
}

void ui_tick(uint64_t now_us)
{
    if (s_page && s_page->tick) {
        s_page->tick(now_us);
    }
}

void ui_header(const char *title, bool back)
{
    lcd_fill_rect(0, 0, LCD_W, HEADER_H, C_PANEL);
    gfx_hline(0, HEADER_H, LCD_W, C_DIM);
    lcd_fill_rect(0, HEADER_H + 1, LCD_W, 1, C_BG);
    s_header_back = back;
    int tx = 8;
    if (back) {
        gfx_button(&k_back, TXT_BACK, C_BG, C_FG, C_FG, 1);
        tx = k_back.w + 10;
    }
    gfx_text(tx, 7, title, C_FG, C_PANEL, 1, 0);
    s_last_clock_s = 0xFFFFFFFFu;
}

void ui_header_clock(uint64_t now_us)
{
    uint32_t s = (uint32_t)(now_us / 1000000u);
    if (s == s_last_clock_s) {
        return;
    }
    s_last_clock_s = s;
    gfx_textf(LCD_W - 8 * 10 - 4, 7, C_DIM, C_PANEL, 1, 8 * 10, "%3lu:%02lu:%02lu",
              (unsigned long)(s / 3600u), (unsigned long)((s / 60u) % 60u),
              (unsigned long)(s % 60u));
}

bool ui_back_pressed(const touch_ev_t *ev)
{
    if (!s_header_back) {
        return false;
    }
    if (ev->type == TE_DOWN) {
        s_back_down = rect_hit(&k_back, ev->x, ev->y);
        if (s_back_down) {
            gfx_button(&k_back, TXT_BACK, C_FG, C_BG, C_ACCENT, 1);
        }
        return false;
    }
    if (ev->type == TE_UP && s_back_down) {
        s_back_down = false;
        if (rect_hit(&k_back, ev->x, ev->y)) {
            return true;
        }
        gfx_button(&k_back, TXT_BACK, C_BG, C_FG, C_FG, 1);
    }
    return false;
}

void ui_clear_content(void)
{
    lcd_fill_rect(0, CONTENT_Y, LCD_W, LCD_H - CONTENT_Y, C_BG);
}

uint16_t ui_status_color(test_status_t st)
{
    switch (st) {
    case TS_PASS: return C_GREEN;
    case TS_FAIL: return C_RED;
    case TS_RUNNING: return C_YELLOW;
    case TS_BLOCKED: return C_ORANGE;
    case TS_SKIPPED: return C_ORANGE;
    default: return C_GRAY;
    }
}

void ui_footer(const char *msg, uint16_t color)
{
    gfx_text(4, LCD_H - FONT_H - 2, msg, color, C_BG, 1, LCD_W - 8);
}

void ui_draw_btn(const ui_btn_t *b, bool pressed)
{
    if (pressed) {
        gfx_button(&b->r, b->label, C_BG, C_FG, C_ACCENT, 1);
    } else {
        gfx_button(&b->r, b->label, C_FG, C_PANEL, C_FG, 1);
    }
}

void ui_draw_btns(const ui_btn_t *b, int n)
{
    for (int i = 0; i < n; i++) {
        ui_draw_btn(&b[i], false);
    }
}

void ui_btn_reset(void)
{
    s_pressed = NULL;
}

int ui_btn_event(const ui_btn_t *b, int n, const touch_ev_t *ev)
{
    if (ev->type == TE_DOWN) {
        for (int i = 0; i < n; i++) {
            if (rect_hit(&b[i].r, ev->x, ev->y)) {
                s_pressed = &b[i];
                ui_draw_btn(&b[i], true);
                return -1;
            }
        }
        return -1;
    }
    if (ev->type == TE_UP && s_pressed >= b && s_pressed < b + n) {
        const ui_btn_t *p = s_pressed;
        s_pressed = NULL;
        ui_draw_btn(p, false);
        if (rect_hit(&p->r, ev->x, ev->y)) {
            return p->id;
        }
    }
    return -1;
}
