/* People: everyone who has written since power-on (newest first), then nodes the
 * radio knows. Used to choose a recipient or an opponent. */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "core/utf8.h"
#include "lang/mb_lang.h"
#include "mb.h"

#define Y0 54
#define RH 28
#define ROWS 8
#define X_NODE 192 /* columns: name, node number, heard and signal */
#define X_SIG 264

static const char *s_title, *s_all;
static void (*s_done)(uint32_t);
static int s_top, s_down = -1;
static uint32_t s_gen, s_t;
static uint32_t s_node[ROWS];

enum { B_ALL = 1, B_ASK, B_UP, B_DOWN };
static ui_btn_t s_btns[] = {
    {{4, 282, 180, 36}, TXT_PPL_EVERYONE, B_ALL},
    {{188, 282, 180, 36}, TXT_PPL_ASK, B_ASK},
    {{372, 282, 50, 36}, "▲", B_UP},
    {{426, 282, 50, 36}, "▼", B_DOWN},
};

static void age(uint32_t ms, char *out, size_t cap)
{
    uint32_t s = ms / 1000u;
    if (s < 60) snprintf(out, cap, "%s", TXT_PPL_NOW);
    else if (s < 3600) snprintf(out, cap, TXT_PPL_MIN, (unsigned long)(s / 60));
    else snprintf(out, cap, TXT_PPL_HOURS, (unsigned long)(s / 3600));
}

static void draw_rows(bool pressed_only)
{
    uint8_t idx[ROSTER_MAX];
    int n = roster_sorted(&g_comm.peers, idx);
    if (s_top > n - ROWS) s_top = n - ROWS;
    if (s_top < 0) s_top = 0;
    for (int r = 0; r < ROWS; r++) {
        if (pressed_only && r != s_down && s_node[r]) continue;
        int y = Y0 + r * RH;
        bool on = r == s_down;
        uint16_t bg = on ? C_FG : C_BG;
        if (s_top + r >= n) {
            s_node[r] = 0;
            lcd_fill_rect(0, y, LCD_W, RH, C_BG);
            continue;
        }
        const peer_t *p = &g_comm.peers.p[idx[s_top + r]];
        char name[40], a[24] = "", col[32]; /* UTF-8: 2 bytes a Cyrillic letter */
        s_node[r] = p->node;
        roster_label(&g_comm.peers, p->node, name, sizeof(name));
        if (p->heard) age(mb_ms() - p->last_ms, a, sizeof(a));
        uint16_t c = on ? C_BG : p->heard ? C_FG : C_DIM;
        lcd_fill_rect(0, y, LCD_W, 5, bg);
        lcd_fill_rect(0, y + 21, LCD_W, RH - 22, bg);
        gfx_hline(0, y + RH - 1, LCD_W, C_PANEL);
        gfx_textf(0, y + 5, c, bg, 1, X_NODE, " %s", name);
        gfx_textf(X_NODE, y + 5, on ? C_BG : C_DIM, bg, 1, X_SIG - X_NODE, "%08lx", (unsigned long)p->node);
        if (p->heard)
            gfx_textf(X_SIG, y + 5, c, bg, 1, LCD_W - X_SIG, TXT_PPL_SIGNAL, utf8_pad(col, sizeof(col), a, 7),
                      p->snr_x4 / 4, (p->snr_x4 < 0 ? -p->snr_x4 : p->snr_x4) % 4 * 10 / 4,
                      p->meshboy ? p->hops ? TXT_PPL_RELAYED : TXT_PPL_DIRECT : TXT_PPL_NO_MESHBOY);
        else
            gfx_text(X_SIG, y + 5, TXT_PPL_KNOWN, c, bg, 1, LCD_W - X_SIG);
    }
    if (n == 0) gfx_text(8, Y0 + 40, TXT_PPL_NOBODY, C_DIM, C_BG, 1, 0);
    s_gen = g_comm.peers.gen;
}

void page_people_header(void)
{
    mb_header(s_title);
}

void people_open(const char *title, const char *all_label, void (*done)(uint32_t node))
{
    s_title = title;
    s_all = all_label;
    s_done = done;
    s_top = 0;
    mode_keep();
    ui_goto(&page_people);
}

static void enter(void)
{
    s_down = -1;
    s_btns[0].label = s_all;
    lcd_fill_screen(C_BG);
    page_people_header();
    gfx_text(8, 35, TXT_PPL_NAME, C_DIM, C_BG, 1, 0);
    gfx_text(X_NODE, 35, TXT_PPL_NODE, C_DIM, C_BG, 1, 0);
    gfx_text(X_SIG, 35, TXT_PPL_HEARD_SIGNAL, C_DIM, C_BG, 1, 0);
    draw_rows(false);
    ui_draw_btns(s_btns, 4);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    uint32_t ms = mb_ms();
    if (s_down < 0 && (g_comm.peers.gen != s_gen || ms - s_t > 30000)) {
        s_t = ms;
        draw_rows(false);
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        s_done(0);
        return;
    }
    switch (ui_btn_event(s_btns, 4, ev)) {
    case B_ALL: s_done(MTC_BROADCAST); return;
    case B_ASK:
        if (!mtc_ready(&g_comm.mt)) toast(C_ORANGE, TXT_PPL_NOT_CONNECTED);
        else if (comm_hello(&g_comm, true, mb_ms())) toast(C_FG, TXT_PPL_ASKING);
        else toast(C_ORANGE, TXT_PPL_JUST_ASKED);
        return;
    case B_UP: s_top -= ROWS - 1; draw_rows(false); return;
    case B_DOWN: s_top += ROWS - 1; draw_rows(false); return;
    }
    int r = (ev->y - Y0) / RH;
    bool in = ev->y >= Y0 && r < ROWS;
    if (ev->type == TE_DOWN && in && s_node[r]) {
        s_down = r;
        draw_rows(true);
    } else if (ev->type == TE_UP && s_down >= 0) {
        uint32_t node = in && r == s_down ? s_node[r] : 0;
        s_down = -1;
        if (node) s_done(node);
        else draw_rows(false);
    }
}

const page_t page_people = {"people", enter, NULL, tick, touch};
