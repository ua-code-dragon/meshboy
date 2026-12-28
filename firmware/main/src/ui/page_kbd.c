/*
 * Text entry for nicknames, settings and chat: the Ukrainian and Latin layouts
 * of the keyboard test (crowpanel_diag/src/ui/page_keyboard.c) without the test
 * procedure. Editing at the end of the text only, see core/utf8.h.
 */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "core/chatlog.h"
#include "core/utf8.h"
#include "lang/mb_lang.h"
#include "mb.h"

static kbd_req_t s_r;
static bool s_lat, s_shift, s_sym;
static utf8_text_t s_text;

static const char *const k_ua_lo[3][13] = {
    {"й", "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "х", "ї", NULL},
    {"ф", "і", "в", "а", "п", "р", "о", "л", "д", "ж", "є", NULL},
    {"ґ", "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", "'", NULL},
};
static const char *const k_ua_up[3][13] = {
    {"Й", "Ц", "У", "К", "Е", "Н", "Г", "Ш", "Щ", "З", "Х", "Ї", NULL},
    {"Ф", "І", "В", "А", "П", "Р", "О", "Л", "Д", "Ж", "Є", NULL},
    {"Ґ", "Я", "Ч", "С", "М", "И", "Т", "Ь", "Б", "Ю", "'", NULL},
};
static const char *const k_lat_lo[3][13] = {
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", NULL},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", NULL},
    {"z", "x", "c", "v", "b", "n", "m", ",", ".", "'", NULL},
};
static const char *const k_lat_up[3][13] = {
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", NULL},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", NULL},
    {"Z", "X", "C", "V", "B", "N", "M", ",", ".", "'", NULL},
};
static const char *const k_sym[3][13] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", NULL},
    {"-", "/", ":", ";", "(", ")", "!", "?", "@", "\"", "&", NULL},
    {".", ",", "«", "»", "—", "…", "№", "%", "+", "=", "_", "#", NULL},
};

#define KEY_Y0 136
#define KEY_H 44
#define NFUNC 7
enum { F_SHIFT, F_LANG, F_SYM, F_SPACE, F_BKSP, F_CLEAR, F_OK };
static const rect_t k_func[NFUNC] = {
    {0, KEY_Y0 + 3 * KEY_H, 56, KEY_H},   {56, KEY_Y0 + 3 * KEY_H, 64, KEY_H},
    {120, KEY_Y0 + 3 * KEY_H, 64, KEY_H}, {184, KEY_Y0 + 3 * KEY_H, 112, KEY_H},
    {296, KEY_Y0 + 3 * KEY_H, 56, KEY_H}, {352, KEY_Y0 + 3 * KEY_H, 56, KEY_H},
    {408, KEY_Y0 + 3 * KEY_H, 72, KEY_H},
};

typedef struct {
    rect_t r;
    const char *label;
} key_t;
static key_t s_keys[40];
static int s_nkeys, s_pressed = -1; /* index into s_keys, or 100 + function */

static const char *const (*layout(void))[13]
{
    if (s_sym) return k_sym;
    if (s_lat) return s_shift ? k_lat_up : k_lat_lo;
    return s_shift ? k_ua_up : k_ua_lo;
}

static void build_keys(void)
{
    const char *const (*rows)[13] = layout();
    s_nkeys = 0;
    for (int r = 0; r < 3; r++) {
        int n = 0;
        while (n < 13 && rows[r][n]) n++;
        int kw = LCD_W / n;
        if (kw > 48) kw = 48;
        int x0 = (LCD_W - kw * n) / 2;
        for (int i = 0; i < n; i++)
            s_keys[s_nkeys++] = (key_t){{(int16_t)(x0 + i * kw), (int16_t)(KEY_Y0 + r * KEY_H),
                                         (int16_t)kw, KEY_H}, rows[r][i]};
    }
}

static const char *func_label(int f)
{
    switch (f) {
    case F_SHIFT: return s_shift ? TXT_KB_SHIFT_ON : "⇧";
    case F_LANG: return s_lat ? TXT_KB_LAT : "УКР"; /* names of the layouts */
    case F_SYM: return s_sym ? "АБВ" : "?123";
    case F_SPACE: return TXT_KB_SPACE;
    case F_BKSP: return "⌫";
    case F_CLEAR: return TXT_KB_CLEAR;
    default: return s_r.ok ? s_r.ok : TXT_KB_OK;
    }
}

static void draw_key(const rect_t *r, const char *label, bool pressed, bool strong)
{
    uint16_t bg = pressed || strong ? C_FG : C_PANEL, fg = pressed || strong ? C_BG : C_FG;
    if (pressed && strong) bg = C_ACCENT;
    lcd_fill_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, bg);
    gfx_rect(r->x, r->y, r->w, r->h, C_DIM);
    gfx_text_center(r, label, fg, bg, 1);
}

static void draw_func(int f, bool pressed)
{
    draw_key(&k_func[f], func_label(f), pressed, f == F_OK && s_text.len_bytes > 0);
}

static void draw_keyboard(void)
{
    build_keys();
    lcd_fill_rect(0, KEY_Y0, LCD_W, LCD_H - KEY_Y0, C_BG);
    for (int i = 0; i < s_nkeys; i++) draw_key(&s_keys[i].r, s_keys[i].label, false, false);
    for (int f = 0; f < NFUNC; f++) draw_func(f, false);
}

#define COLS 57
static void draw_text(void)
{
    static char shown[UTF8_TEXT_CAP + 4];
    uint16_t at[6];
    snprintf(shown, sizeof(shown), "%s_", s_text.buf);
    int n = text_wrap(shown, COLS, mb_cell_w, at, 6), first = n > 3 ? n - 3 : 0;
    size_t len = strlen(shown);
    for (int i = 0; i < 3; i++) {
        static char line[COLS * 4 + 1];
        line[0] = '\0';
        if (first + i < n) {
            size_t a = at[first + i], b = first + i + 1 < n ? at[first + i + 1] : len;
            memcpy(line, shown + a, b - a);
            line[b - a] = '\0';
        }
        gfx_audit_data(true); /* what the user typed */
        gfx_text(8, 38 + i * 18, line, C_WHITE, C_BG, 1, LCD_W - 16);
        gfx_audit_data(false);
    }
    if (s_text.overflow)
        gfx_textf(8, 112, C_RED, C_BG, 1, LCD_W - 16, TXT_KB_FULL,
                  s_text.len_bytes, s_text.max_bytes);
    else if (s_r.hint)
        gfx_text(8, 112, s_r.hint, C_DIM, C_BG, 1, LCD_W - 16);
    draw_func(F_OK, false);
}

void page_kbd_header(void)
{
    mb_header(s_r.title);
}

const char *kbd_text(void)
{
    return s_text.buf;
}

void kbd_open(const kbd_req_t *r)
{
    s_r = *r;
    s_lat = r->latin;
    s_shift = s_sym = false;
    uint16_t cps = r->max_cps ? r->max_cps : r->max_bytes;
    utf8_text_init(&s_text, r->max_bytes, cps);
    utf8_text_append_str(&s_text, r->initial);
    s_text.overflow = false;
    mode_keep();
    ui_goto(&page_kbd);
}

static keywatch_t s_watch;

static void enter(void)
{
    s_pressed = -1;
    keys_sync(&s_watch);
    lcd_fill_screen(C_BG);
    page_kbd_header();
    draw_keyboard();
    draw_text();
}

static void on_func(int f)
{
    switch (f) {
    case F_SHIFT: s_shift = !s_shift; s_sym = false; draw_keyboard(); return;
    case F_LANG: s_lat = !s_lat; s_sym = false; draw_keyboard(); return;
    case F_SYM: s_sym = !s_sym; draw_keyboard(); return;
    case F_SPACE: utf8_text_append_cp(&s_text, ' '); break;
    case F_BKSP: utf8_text_backspace(&s_text); s_text.overflow = false; break;
    case F_CLEAR: utf8_text_clear(&s_text); break;
    case F_OK: {
        static char done[UTF8_TEXT_CAP + 1]; /* done() may open this page again */
        snprintf(done, sizeof(done), "%s", s_text.buf);
        s_r.done(done);
        return;
    }
    }
    draw_text();
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        s_r.done(NULL);
        return;
    }
    if (ev->type == TE_DOWN) {
        s_pressed = -1;
        for (int i = 0; i < s_nkeys; i++)
            if (rect_hit(&s_keys[i].r, ev->x, ev->y)) {
                s_pressed = i;
                draw_key(&s_keys[i].r, s_keys[i].label, true, false);
                return;
            }
        for (int f = 0; f < NFUNC; f++)
            if (rect_hit(&k_func[f], ev->x, ev->y)) {
                s_pressed = 100 + f;
                draw_func(f, true);
                return;
            }
        return;
    }
    if (ev->type != TE_UP || s_pressed < 0) return;
    int p = s_pressed;
    s_pressed = -1;
    if (p >= 100) {
        draw_func(p - 100, false);
        if (rect_hit(&k_func[p - 100], ev->x, ev->y)) on_func(p - 100);
        return;
    }
    draw_key(&s_keys[p].r, s_keys[p].label, false, false);
    if (!rect_hit(&s_keys[p].r, ev->x, ev->y)) return;
    utf8_text_append_str(&s_text, s_keys[p].label);
    draw_text();
    if (s_shift && !s_sym) { /* shift works for one letter */
        s_shift = false;
        draw_keyboard();
    }
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (keys_button(&s_watch, BTN_A)) on_func(F_OK);
}

const page_t page_kbd = {"text", enter, NULL, tick, touch};
