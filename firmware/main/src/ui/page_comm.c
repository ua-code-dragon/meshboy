/*
 * 10 COMMUNICATOR: nickname, channel, key and radio settings. SAVE keeps them
 * in this device. SAVE + WRITE TO RADIO also sends them to the ThinkNode over
 * the UART, lets it restart and compares what it reads back.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "lang/mb_lang.h"
#include "mb.h"

#define RY(i) (34 + (i) * 26)
enum { R_NICK = 0, R_CHANNEL, R_KEY, R_REGION, R_SPEED, R_ZONE, R_CLOCK, NROW };
static const char *const k_name[NROW] = {TXT_COMM_NICK,  TXT_COMM_CHANNEL, TXT_COMM_KEY,  TXT_COMM_REGION,
                                         TXT_COMM_SPEED, TXT_COMM_ZONE,    TXT_COMM_CLOCK};

static mb_settings_t s_e;
static bool s_editing;       /* s_e holds changes that are not saved yet */
static int s_down = -1;
static uint32_t s_gen;
static char s_note[128]; /* UTF-8: 2 bytes a Cyrillic letter */
static uint16_t s_note_c;

enum { B_SAVE = 1, B_WRITE, B_READ };
static const ui_btn_t k_btns[] = {
    {{4, 284, 100, 34}, TXT_COMM_SAVE, B_SAVE},
    {{108, 284, 236, 34}, TXT_COMM_WRITE, B_WRITE},
    {{348, 284, 128, 34}, TXT_COMM_READ, B_READ},
};

static void draw_row(int i)
{
    char v[128], fp[9]; /* UTF-8: 2 bytes a Cyrillic letter */
    uint16_t c = C_FG;
    switch (i) {
    case R_NICK:
        snprintf(v, sizeof(v), "%s%s", s_e.nick, s_e.nick_set ? "" : TXT_COMM_NICK_TAP);
        if (!s_e.nick_set) c = C_ACCENT;
        break;
    case R_CHANNEL: snprintf(v, sizeof(v), "%s", s_e.ch_name); break;
    case R_KEY:
        mbs_fingerprint(s_e.psk, 32, fp);
        snprintf(v, sizeof(v), TXT_COMM_KEY_FMT,
                 mbs_key_is_standard(s_e.psk, 32) ? TXT_COMM_KEY_STD : TXT_COMM_KEY_PHRASE, fp);
        break;
    case R_REGION:
        snprintf(v, sizeof(v), "%s", mbs_label(mbs_regions, mbs_nregions, s_e.region));
        for (int k = 0; k < mbs_nregions; k++)
            if (mbs_regions[k].id == s_e.region)
                snprintf(v, sizeof(v), "%s  %s", mbs_regions[k].name, mbs_regions[k].info);
        break;
    case R_SPEED:
        snprintf(v, sizeof(v), "%s", mbs_label(mbs_presets, mbs_npresets, s_e.preset));
        for (int k = 0; k < mbs_npresets; k++)
            if (mbs_presets[k].id == s_e.preset)
                snprintf(v, sizeof(v), "%s  %s", mbs_presets[k].name, mbs_presets[k].info);
        break;
    case R_ZONE:
        snprintf(v, sizeof(v), TXT_COMM_ZONE_FMT, s_e.tz_min / 60, abs(s_e.tz_min) % 60);
        break;
    default: {
        uint32_t u = comm_unix(&g_comm, mb_ms());
        static const char *const src[] = {TXT_COMM_CLK_NONE, TXT_COMM_CLK_FRIEND, TXT_COMM_CLK_RADIO,
                                          TXT_COMM_CLK_HAND};
        char t[6];
        mb_time_text(u, t);
        snprintf(v, sizeof(v), "%s  %s", t, src[g_comm.clk_src & 3]);
        break;
    }
    }
    bool on = s_down == i;
    uint16_t bg = on ? C_FG : C_PANEL;
    lcd_fill_rect(4, RY(i), 472, 24, bg);
    gfx_text(10, RY(i) + 4, k_name[i], on ? C_BG : C_DIM, bg, 1, 84);
    gfx_text(98, RY(i) + 4, v, on ? C_BG : c, bg, 1, 374);
}

static void differences(uint8_t d, char *out, size_t cap)
{
    snprintf(out, cap, "%s%s%s%s", d & MTC_D_OWNER ? TXT_COMM_DIFF_NAME : "", d & MTC_D_LORA ? TXT_COMM_DIFF_LORA : "",
             d & MTC_D_DEVICE ? TXT_COMM_DIFF_ROLE : "", d & MTC_D_CHANNEL ? TXT_COMM_DIFF_CHANNEL : "");
}

static void draw_status(void)
{
    const mtc_t *m = &g_comm.mt;
    const mtc_radio_t *r = &m->r;
    char d[96]; /* UTF-8: 2 bytes a Cyrillic letter */
    int y = RY(NROW) + 4;
    if (m->st == MTC_READY) {
        mtc_want_t w;
        mbs_want(&s_e, &w);
        uint8_t df = mtc_diff(m, &w);
        gfx_textf(8, y, C_FG, C_BG, 1, 464, TXT_COMM_RADIO_ID, (unsigned long)r->node, r->fw);
        differences(df, d, sizeof(d));
        gfx_textf(8, y + 17, df ? C_ACCENT : C_GREEN, C_BG, 1, 464, df ? TXT_COMM_DIFF : TXT_COMM_SAME, df ? d : "");
    } else {
        gfx_textf(8, y, C_ORANGE, C_BG, 1, 464, TXT_COMM_RADIO_ST,
                  m->st == MTC_OFF ? TXT_COMM_NO_RADIO : mtc_state_text(m->st));
        gfx_text(8, y + 17, "", C_FG, C_BG, 1, 464);
    }
    const char *n = s_note;
    uint16_t c = s_note_c;
    if (m->apply != MTC_AP_NONE) {
        n = mtc_apply_text(m->apply);
        c = m->apply == MTC_AP_OK || m->apply == MTC_AP_ALREADY ? C_GREEN
            : m->apply == MTC_AP_RUNNING                         ? C_ACCENT : C_RED;
    } else if (!n[0] && s_editing) {
        n = TXT_COMM_CHANGED;
        c = C_ACCENT;
    } else if (!n[0] && mbs_key_is_standard(s_e.psk, 32)) {
        n = TXT_COMM_STD_KEY;
        c = C_DIM;
    }
    gfx_text(8, y + 34, n, c, C_BG, 1, 464);
}

void page_comm_header(void)
{
    mb_header(TXT_COMM_TITLE);
}

static void enter(void)
{
    if (!s_editing) s_e = g_set;
    s_down = -1;
    lcd_fill_screen(C_BG);
    page_comm_header();
    for (int i = 0; i < NROW; i++) draw_row(i);
    draw_status();
    ui_draw_btns(k_btns, 3);
}

static void note(uint16_t c, const char *t)
{
    g_comm.mt.apply = g_comm.mt.apply == MTC_AP_RUNNING ? MTC_AP_RUNNING : MTC_AP_NONE;
    snprintf(s_note, sizeof(s_note), "%s", t);
    s_note_c = c;
}

static void tick(uint64_t now)
{
    static uint32_t t;
    (void)now;
    mb_status_tick();
    uint32_t ms = mb_ms(), g = g_comm.mt.st * 100u + g_comm.mt.apply * 10u + g_comm.mt.syncs;
    if (g != s_gen || ms - t > 2000) {
        if (g != s_gen) draw_row(R_KEY);
        s_gen = g;
        t = ms;
        if (s_down != R_CLOCK) draw_row(R_CLOCK);
        draw_status();
    }
}

static void changed(void)
{
    s_editing = true;
    note(C_FG, "");
}

static void set_nick(const char *t)
{
    if (t && mbp_nick_ok(t)) {
        snprintf(s_e.nick, sizeof(s_e.nick), "%s", t);
        s_e.nick_set = 1;
        changed();
    } else if (t) {
        note(C_RED, TXT_COMM_NICK_BAD);
    }
    ui_goto(&page_comm);
}

static void set_channel(const char *t)
{
    if (t && t[0]) {
        snprintf(s_e.ch_name, sizeof(s_e.ch_name), "%s", t);
        changed();
    }
    ui_goto(&page_comm);
}

static void set_phrase(const char *t)
{
    if (t && strlen(t) >= 8) {
        mbs_key_from_passphrase(&s_e, t);
        changed();
        note(C_ACCENT, TXT_COMM_PHRASE_SET);
    } else if (t && !t[0]) {
        mbs_key_standard(&s_e);
        changed();
    } else if (t) {
        note(C_RED, TXT_COMM_PHRASE_SHORT);
    }
    ui_goto(&page_comm);
}

static void set_clock(const char *t)
{
    int h, m;
    if (t && sscanf(t, "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
        /* keep the date if one is known; a date is not shown anywhere */
        uint32_t ms = mb_ms(), u = comm_unix(&g_comm, ms);
        int64_t day = ((int64_t)(u ? u : 1797724800u) + s_e.tz_min * 60) / 86400;
        int64_t v = day * 86400 + h * 3600 + m * 60 - s_e.tz_min * 60;
        comm_set_clock(&g_comm, (uint32_t)v, CLK_MANUAL, ms);
        note(C_GREEN, TXT_COMM_CLOCK_SET);
    } else if (t) {
        note(C_RED, TXT_COMM_CLOCK_BAD);
    }
    ui_goto(&page_comm);
}

static void ask(const char *title, const char *hint, const char *init, int max, int cps, bool latin,
                void (*done)(const char *))
{
    static kbd_req_t r;
    memset(&r, 0, sizeof(r));
    r.title = title;
    r.hint = hint;
    r.max_bytes = (uint16_t)max;
    r.max_cps = (uint16_t)cps;
    r.latin = latin;
    r.done = done;
    snprintf(r.initial, sizeof(r.initial), "%s", init);
    kbd_open(&r);
}

static uint8_t next_choice(const mbs_choice_t *t, int n, uint8_t id)
{
    for (int i = 0; i < n; i++)
        if (t[i].id == id) return t[(i + 1) % n].id;
    return t[0].id;
}

static void row(int i)
{
    switch (i) {
    case R_NICK:
        ask(TXT_COMM_NICK, TXT_COMM_NICK_HINT, s_e.nick_set ? s_e.nick : "", MBP_NICK_MAX, 10, false, set_nick);
        return;
    case R_CHANNEL:
        ask(TXT_COMM_CHANNEL, TXT_COMM_CHANNEL_HINT, s_e.ch_name, 11, 11, true, set_channel);
        return;
    case R_KEY:
        ask(TXT_COMM_PHRASE_TITLE, TXT_COMM_PHRASE_HINT, "", 64, 64, false, set_phrase);
        return;
    case R_CLOCK: ask(TXT_COMM_CLOCK_TITLE, TXT_COMM_CLOCK_HINT, "", 5, 5, true, set_clock); return;
    case R_REGION: s_e.region = next_choice(mbs_regions, mbs_nregions, s_e.region); break;
    case R_SPEED: s_e.preset = next_choice(mbs_presets, mbs_npresets, s_e.preset); break;
    case R_ZONE: s_e.tz_min = s_e.tz_min >= 840 ? -720 : (int16_t)(s_e.tz_min + 60); break;
    }
    changed();
    draw_row(i);
    if (i == R_REGION)
        note(C_ACCENT, TXT_COMM_REGION_NOTE);
    draw_status();
}

static bool save(void)
{
    uint8_t level = g_set.ai_level, colour = g_set.ai_colour, sound = g_set.sound, dark = g_set.board_dark;
    g_set = s_e; /* the other pages own these four */
    g_set.ai_level = level;
    g_set.ai_colour = colour;
    g_set.sound = sound;
    g_set.board_dark = dark;
    comm_set_nick(&g_comm, g_set.nick);
    persist_status_t st = mb_save_settings();
    s_editing = false;
    note(st == PERSIST_OK ? C_GREEN : C_RED, st == PERSIST_OK ? TXT_COMM_SAVED : TXT_COMM_NOT_SAVED);
    return st == PERSIST_OK;
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        s_editing = false; /* unsaved changes are dropped */
        s_note[0] = '\0';
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_btns, 3, ev);
    if (id == B_SAVE) {
        save();
        draw_status();
    } else if (id == B_WRITE) {
        mtc_want_t w;
        if (save()) {
            mbs_want(&g_set, &w);
            mtc_apply_settings(&g_comm.mt, mb_ms(), &w);
        }
        draw_status();
    } else if (id == B_READ) {
        note(C_FG, "");
        if (g_comm.mt.st == MTC_READY) mtc_start(&g_comm.mt, mb_ms());
        draw_status();
    }
    if (ev->type == TE_DOWN) {
        for (int i = 0; i < NROW; i++)
            if (ev->y >= RY(i) && ev->y < RY(i) + 24) {
                s_down = i;
                draw_row(i);
            }
    } else if (ev->type == TE_UP && s_down >= 0) {
        int i = s_down;
        s_down = -1;
        draw_row(i);
        if (ev->y >= RY(i) && ev->y < RY(i) + 24) row(i);
    }
}

const page_t page_comm = {"communicator", enter, NULL, tick, touch};
