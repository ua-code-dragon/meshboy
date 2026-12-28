/*
 * KEY SETUP: which AD key or button does what in the games (core/keymap.h).
 * Opened from the list of games and from the title of SIGNAL RUN. CHANGE asks
 * for one key, ASSIGN ALL for one after another; a key that is in use changes
 * places. Nothing is kept before SAVE.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "pico/stdlib.h"
#include "ui/page_adkey.h"

#define ROW_Y(f) (56 + (f) * 29)
#define ROW_H 27
#define MSG_Y 262
enum { B_ALL = 0, B_DEFAULTS, B_CANCEL, B_SAVE, B_CHANGE };
#define NB (B_CHANGE + KF_COUNT)

static ui_btn_t s_btns[NB] = {
    {{4, 282, 114, 36}, TXT_GAME_SU_ALL, B_ALL},
    {{122, 282, 114, 36}, TXT_GAME_SU_DEFAULTS, B_DEFAULTS},
    {{240, 282, 114, 36}, TXT_GAME_CANCEL, B_CANCEL},
    {{358, 282, 118, 36}, TXT_GAME_SAVE, B_SAVE},
};
static const page_t *s_from = &page_games;
static keywatch_t s_keys;
static keymap_t s_edit;
static keymap_seq_t s_seq;
static int s_wait = -1;            /* function waiting for a key (CHANGE) */
static uint32_t s_blink;
static bool s_blink_on;

static int awaited(void)
{
    return s_seq.active ? s_seq.step : s_wait;
}

static void message(uint16_t color, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void message(uint16_t color, const char *fmt, ...)
{
    static char t[192]; /* UTF-8 */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(t, sizeof(t), fmt, ap);
    va_end(ap);
    gfx_text(8, MSG_Y, t, color, C_BG, 1, LCD_W - 16);
}

/* What a function also does, or where it is the same as another one */
static const char *hint(int f)
{
    switch (f) {
    case KF_LEFT: return TXT_KEYS_H_LEFT;
    case KF_RIGHT: return TXT_KEYS_H_RIGHT;
    case KF_ENTER: return TXT_KEYS_H_ENTER;
    case KF_FIRE: return TXT_KEYS_H_FIRE;
    case KF_BOMB: return TXT_KEYS_H_BOMB;
    default: return "";
    }
}

static void draw_row(int f)
{
    int y = ROW_Y(f);
    bool wait = awaited() == f;
    uint16_t c = wait ? C_ACCENT : s_seq.active && f > s_seq.step ? C_DIM : C_FG;
    gfx_text(8, y + 5, keys_func_text(f), c, C_BG, 1, 76);
    lcd_fill_rect(88, y, 238, ROW_H, C_BG);
    if (wait) {
        gfx_text(92, y + 5, s_blink_on ? TXT_KEYS_WAIT : "", C_ACCENT, C_BG, 1, 232);
    } else {
        const char *k = keys_label(s_edit.in[f]);
        gfx_rect(88, y + 1, 56, ROW_H - 2, c == C_DIM ? C_DIM : C_FG);
        gfx_text(88 + (56 - gfx_text_width(k, 1)) / 2, y + 5, k, c, C_BG, 1, 0);
        gfx_text(152, y + 5, hint(f), C_DIM, C_BG, 1, 174);
    }
    ui_draw_btn(&s_btns[B_CHANGE + f], wait);
}

static void draw_rows(void)
{
    for (int f = 0; f < KF_COUNT; f++) draw_row(f);
}

static void ask(void)
{
    if (s_seq.active) message(C_ACCENT, TXT_KEYS_ASK_ALL, keys_func_text(s_seq.step), s_seq.step + 1, KF_COUNT);
    else message(C_ACCENT, TXT_KEYS_ASK, keys_func_text(s_wait));
}

void page_keys_header(void)
{
    mb_header(TXT_KEYS_TITLE);
}

void keys_open(void)
{
    s_from = ui_current();
    ui_goto(&page_keys);
}

static void enter(void)
{
    s_edit = *keys_map();
    s_seq.active = false;
    s_wait = -1;
    keys_sync(&s_keys);
    for (int f = 0; f < KF_COUNT; f++)
        s_btns[B_CHANGE + f] = (ui_btn_t){{334, (int16_t)ROW_Y(f), 142, ROW_H}, TXT_GAME_SU_CHANGE, B_CHANGE + f};
    lcd_fill_screen(C_BG);
    page_keys_header();
    gfx_text(8, 36, TXT_KEYS_ABOUT, C_DIM, C_BG, 1, 0);
    ui_btn_reset();
    draw_rows();
    ui_draw_btns(s_btns, B_CHANGE);
    if (adk_rt_ready()) message(C_DIM, "%s", TXT_GAME_SU_HELP);
    else message(C_ORANGE, "%s", TXT_KEYS_NOT_CAL);
}

static void key(int in)
{
    if (s_seq.active) {
        keymap_step_t r = keymap_seq_key(&s_seq, in);
        if (r == KMS_TAKEN) {
            message(C_ORANGE, TXT_GAME_SU_TAKEN, keys_label(in), keys_func_text(keymap_func_of(&s_seq.map, in)));
            return;
        }
        s_edit = s_seq.map;
        draw_rows();
        if (r == KMS_DONE) message(C_FG, "%s", TXT_KEYS_DONE);
        else ask();
        return;
    }
    int had = keymap_func_of(&s_edit, in);
    if (s_wait < 0) { /* only shows what the key does */
        message(C_FG, "%s = %s", keys_label(in), keys_func_text(had));
        return;
    }
    int f = s_wait, old = s_edit.in[f];
    keymap_assign(&s_edit, f, in);
    s_wait = -1;
    draw_rows();
    if (had == f) message(C_FG, "%s = %s", keys_func_text(f), keys_label(in));
    else message(C_FG, TXT_GAME_SU_MOVED, keys_func_text(f), keys_label(in), keys_func_text(had), keys_label(old));
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    for (int i = 1; i <= KI_LAST; i++)
        if (keys_input(&s_keys, i)) {
            beep(1000, 25);
            key(i);
        }
    if (mb_ms() - s_blink < 400) return;
    s_blink = mb_ms();
    s_blink_on = !s_blink_on;
    if (awaited() >= 0) draw_row(awaited());
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(s_from); /* the same as CANCEL */
        return;
    }
    int id = ui_btn_event(s_btns, NB, ev);
    switch (id) {
    case -1: return;
    case B_ALL:
        keymap_seq_start(&s_seq, &s_edit);
        s_wait = -1;
        break;
    case B_DEFAULTS:
        keymap_default(&s_edit);
        s_seq.active = false;
        s_wait = -1;
        draw_rows();
        message(C_FG, "%s", TXT_KEYS_DEFAULTS);
        return;
    case B_CANCEL: ui_goto(s_from); return;
    case B_SAVE: {
        persist_status_t st = keys_map_save(&s_edit); /* valid at every step of ASSIGN ALL */
        ui_goto(s_from);
        if (st == PERSIST_OK) toast(C_GREEN, "%s", TXT_GAME_KEYS_SAVED);
        else toast(C_RED, TXT_GAME_KEYS_NOT_SAVED, persist_status_text(st));
        return;
    }
    default:
        s_seq.active = false;
        s_wait = id - B_CHANGE;
        break;
    }
    s_blink = mb_ms();
    s_blink_on = true;
    draw_rows();
    ask();
}

const page_t page_keys = {"keys", enter, NULL, tick, touch};
