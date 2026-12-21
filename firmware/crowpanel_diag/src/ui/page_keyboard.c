/*
 * Keyboard test: Ukrainian (ЙЦУКЕН, incl. Ґ Є І Ї and apostrophe), Latin
 * (QWERTY), digits/symbols. Editing is END-ONLY (see core/utf8.h); input is
 * bounded to CFG_KBD_MAX_CPS code points / CFG_KBD_MAX_BYTES bytes.
 */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "core/utf8.h"
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "ui.h"

enum { L_UA = 0, L_LAT = 1 };
static int s_lang = L_UA;
static bool s_shift, s_sym;
static utf8_text_t s_text;
static uint32_t s_backspaces, s_switches, s_clears, s_keys;
static bool s_entered;
static int s_mismatch = -2;

/* Rows of key labels; each label is one UTF-8 character. NULL terminates. */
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
    {"'", "’", "ʼ", "«", "»", "—", "…", "№", "%", "+", "=", "_", NULL},
};

#define KEY_Y0 136
#define KEY_H 44
#define NFUNC 7
enum { F_SHIFT, F_LANG, F_SYM, F_SPACE, F_BKSP, F_CLEAR, F_ENTER };
static const rect_t k_func[NFUNC] = {
    {0, KEY_Y0 + 3 * KEY_H, 56, KEY_H},   {56, KEY_Y0 + 3 * KEY_H, 64, KEY_H},
    {120, KEY_Y0 + 3 * KEY_H, 64, KEY_H}, {184, KEY_Y0 + 3 * KEY_H, 120, KEY_H},
    {304, KEY_Y0 + 3 * KEY_H, 56, KEY_H}, {360, KEY_Y0 + 3 * KEY_H, 56, KEY_H},
    {416, KEY_Y0 + 3 * KEY_H, 64, KEY_H},
};

typedef struct {
    rect_t r;
    const char *label;
} key_t;
#define MAXKEYS 40
static key_t s_keys_l[MAXKEYS];
static int s_nkeys;
static int s_pressed = -1; /* index into keys, or 100+func */

enum { B_MATCH_OK = 1, B_MATCH_BAD };
static const ui_btn_t k_confirm[] = {
    {{230, 0, 124, HEADER_H}, TXT_KBD_BTN_MATCH, B_MATCH_OK},
    {{356, 0, 124, HEADER_H}, TXT_KBD_BTN_MISMATCH, B_MATCH_BAD},
};

static const char *const (*layout(void))[13]
{
    if (s_sym) return k_sym;
    if (s_lang == L_UA) return s_shift ? k_ua_up : k_ua_lo;
    return s_shift ? k_lat_up : k_lat_lo;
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
        for (int i = 0; i < n && s_nkeys < MAXKEYS; i++) {
            s_keys_l[s_nkeys].r = (rect_t){(int16_t)(x0 + i * kw), (int16_t)(KEY_Y0 + r * KEY_H),
                                           (int16_t)kw, KEY_H};
            s_keys_l[s_nkeys].label = rows[r][i];
            s_nkeys++;
        }
    }
}

static const char *func_label(int f)
{
    switch (f) {
    case F_SHIFT: return s_shift ? TXT_KBD_SHIFT_ON : TXT_KBD_SHIFT;
    case F_LANG: return s_lang == L_UA ? TXT_KBD_LANG_UA : TXT_KBD_LANG_LAT;
    case F_SYM: return s_sym ? TXT_KBD_TO_LETTERS : TXT_KBD_TO_SYMBOLS;
    case F_SPACE: return TXT_KBD_SPACE;
    case F_BKSP: return TXT_KBD_BKSP;
    case F_CLEAR: return TXT_KBD_CLEAR;
    case F_ENTER: return TXT_KBD_ENTER;
    }
    return "?";
}

static void draw_key(const rect_t *r, const char *label, bool pressed)
{
    uint16_t bg = pressed ? C_FG : C_PANEL, fg = pressed ? C_BG : C_FG;
    lcd_fill_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, bg);
    gfx_rect(r->x, r->y, r->w, r->h, C_DIM);
    gfx_text_center(r, label, fg, bg, 1);
}

static void draw_keyboard(void)
{
    build_keys();
    lcd_fill_rect(0, KEY_Y0, LCD_W, LCD_H - KEY_Y0, C_BG);
    for (int i = 0; i < s_nkeys; i++) draw_key(&s_keys_l[i].r, s_keys_l[i].label, false);
    for (int f = 0; f < NFUNC; f++) draw_key(&k_func[f], func_label(f), false);
}

/* Draw the edit buffer wrapped over 2 lines of 58 columns with an end cursor. */
static void draw_text(void)
{
    char line[2][CFG_KBD_MAX_BYTES + 8];
    int li = 0, w = 0;
    size_t lb = 0;
    line[0][0] = line[1][0] = '\0';
    const char *s = s_text.buf;
    size_t len = strlen(s), i = 0;
    while (i < len && li < 2) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) n = 1;
        char tmp[8] = {0};
        memcpy(tmp, s + i, (size_t)n);
        int gw = gfx_text_width(tmp, 1);
        if (w + gw > 464) {
            line[li][lb] = '\0';
            li++;
            lb = 0;
            w = 0;
            if (li >= 2) break;
        }
        memcpy(&line[li][lb], s + i, (size_t)n);
        lb += (size_t)n;
        line[li][lb] = '\0';
        w += gw;
        i += (size_t)n;
    }
    if (li < 2 && lb + 1 < sizeof(line[0])) {
        line[li][lb] = '_';
        line[li][lb + 1] = '\0';
    }
    gfx_text(8, 36, line[0], C_WHITE, C_BG, 1, LCD_W - 16);
    gfx_text(8, 54, line[1], C_WHITE, C_BG, 1, LCD_W - 16);
    gfx_textf(8, 96, s_text.overflow ? C_RED : C_DIM, C_BG, 1, LCD_W - 16, TXT_KBD_COUNTS,
              s_text.len_cps, s_text.max_cps, s_text.len_bytes, s_text.max_bytes,
              s_text.overflow ? TXT_KBD_LIMIT : "", (unsigned long)s_backspaces,
              (unsigned long)s_switches);
    int mm = utf8_first_mismatch(s_text.buf, CFG_KBD_REFERENCE);
    if (s_entered && mm < 0) {
        gfx_text(8, 114, TXT_KBD_MATCHES, C_GREEN, C_BG, 1, LCD_W - 16);
    } else if (s_entered) {
        gfx_textf(8, 114, C_RED, C_BG, 1, LCD_W - 16, TXT_KBD_MISMATCH_AT, mm);
    } else {
        gfx_text(8, 114, TXT_KBD_HINT, C_DIM, C_BG, 1, LCD_W - 16);
    }
}

static void draw_all(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_KBD_TITLE, true);
    if (s_entered && s_mismatch == -1) {
        ui_draw_btns(k_confirm, 2);
    }
    gfx_text(8, 74, TXT_KBD_REF CFG_KBD_REFERENCE, C_ACCENT, C_BG, 1, LCD_W - 16);
    draw_text();
    draw_keyboard();
}

static int glyph_coverage_missing(void)
{
    int miss = gfx_missing_glyphs(CFG_KBD_REFERENCE);
    const char *const (*sets[5])[13] = {k_ua_lo, k_ua_up, k_lat_lo, k_lat_up, k_sym};
    for (int s = 0; s < 5; s++)
        for (int r = 0; r < 3; r++)
            for (int i = 0; i < 13 && sets[s][r][i]; i++) miss += gfx_missing_glyphs(sets[s][r][i]);
    return miss;
}

static void enter(void)
{
    if (s_text.max_cps == 0) {
        utf8_text_init(&s_text, CFG_KBD_MAX_BYTES, CFG_KBD_MAX_CPS);
    }
    draw_all();
    int miss = glyph_coverage_missing();
    ui_footer(miss ? TXT_KBD_GLYPHS_MISSING : TXT_KBD_GLYPHS_OK, miss ? C_RED : C_DIM);
}

static void tick(uint64_t now)
{
    /* the clock would draw over the MISMATCH button */
    if (!(s_entered && s_mismatch == -1)) ui_header_clock(now);
}

static void after_edit(void)
{
    bool had_confirm = s_entered && s_mismatch == -1;
    s_entered = false;
    if (had_confirm) {
        draw_all(); /* removes the confirm buttons from the header */
    } else {
        draw_text();
    }
}

static void on_func(int f)
{
    switch (f) {
    case F_SHIFT: s_shift = !s_shift; draw_keyboard(); return;
    case F_LANG:
        s_lang = (s_lang == L_UA) ? L_LAT : L_UA;
        s_sym = false;
        s_switches++;
        draw_keyboard();
        break;
    case F_SYM: s_sym = !s_sym; s_switches++; draw_keyboard(); break;
    case F_SPACE: utf8_text_append_cp(&s_text, ' '); break;
    case F_BKSP:
        if (utf8_text_backspace(&s_text)) s_backspaces++;
        break;
    case F_CLEAR: utf8_text_clear(&s_text); s_clears++; break;
    case F_ENTER: {
        s_entered = true;
        s_mismatch = utf8_first_mismatch(s_text.buf, CFG_KBD_REFERENCE);
        app_set_keyboard_result(s_text.buf, s_mismatch, false);
        if (s_mismatch < 0) {
            results_set(T_KEYBOARD, TS_RUNNING, app_uptime_ms(), "%s", TXT_KBD_R_MATCH_WAIT);
        } else {
            results_set(T_KEYBOARD, TS_NOT_RUN, app_uptime_ms(), TXT_KBD_R_INCOMPLETE,
                        s_mismatch);
        }
        draw_all();
        return;
    }
    }
    after_edit();
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    if (s_entered && s_mismatch == -1) {
        int id = ui_btn_event(k_confirm, 2, ev);
        if (id == B_MATCH_OK || id == B_MATCH_BAD) {
            bool proc = s_backspaces > 0 && s_switches > 0;
            bool pass = (id == B_MATCH_OK) && proc;
            app_set_keyboard_result(s_text.buf, s_mismatch, id == B_MATCH_OK);
            results_set(T_KEYBOARD, pass ? TS_PASS : TS_FAIL, app_uptime_ms(), "%s",
                        id == B_MATCH_BAD ? TXT_KBD_R_DIFFERS
                        : proc            ? TXT_KBD_R_CONFIRMED
                                          : TXT_KBD_R_PROC_INCOMPLETE);
            results_detail(T_KEYBOARD, TXT_KBD_D_STATS, s_text.len_cps,
                           (unsigned long)s_backspaces, (unsigned long)s_switches,
                           (unsigned long)s_clears);
            s_entered = false;
            draw_all();
            ui_footer(pass ? TXT_KBD_PASS_RECORDED : TXT_KBD_FAIL_RECORDED,
                      pass ? C_GREEN : C_RED);
            return;
        }
    }
    if (ev->type == TE_DOWN) {
        s_pressed = -1;
        for (int i = 0; i < s_nkeys; i++) {
            if (rect_hit(&s_keys_l[i].r, ev->x, ev->y)) {
                s_pressed = i;
                draw_key(&s_keys_l[i].r, s_keys_l[i].label, true);
                return;
            }
        }
        for (int f = 0; f < NFUNC; f++) {
            if (rect_hit(&k_func[f], ev->x, ev->y)) {
                s_pressed = 100 + f;
                draw_key(&k_func[f], func_label(f), true);
                return;
            }
        }
        return;
    }
    if (ev->type != TE_UP || s_pressed < 0) {
        return;
    }
    int p = s_pressed;
    s_pressed = -1;
    if (p >= 100) {
        int f = p - 100;
        draw_key(&k_func[f], func_label(f), false);
        if (rect_hit(&k_func[f], ev->x, ev->y)) on_func(f);
        return;
    }
    draw_key(&s_keys_l[p].r, s_keys_l[p].label, false);
    if (!rect_hit(&s_keys_l[p].r, ev->x, ev->y)) {
        return;
    }
    s_keys++;
    utf8_text_append_str(&s_text, s_keys_l[p].label);
    if (s_shift && !s_sym) {
        s_shift = false; /* one-shot shift */
        draw_keyboard();
    }
    after_edit();
}

static void leave(void)
{
    results_abandon(T_KEYBOARD, app_uptime_ms(), TXT_KBD_R_NOT_CONFIRMED);
}

const page_t page_keyboard = {"keyboard", enter, leave, tick, touch};
