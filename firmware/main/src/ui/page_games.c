/* Game mode: the list of games and the invitations received. To add a game:
 * put it in k_games; a paired game also needs its rules in mb.c (gp_rules_t). */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "ui/page_game.h"

typedef struct {
    const char *name, *about;
    void (*solo)(void);
    const char *solo_label;
    uint8_t paired;         /* MBG_*, 0 = single player only */
} game_def_t;

static void run_signal(void) { ui_goto(&page_game); }
static const game_def_t k_games[] = {
    {TXT_GAME_NAME, TXT_GAMES_SR_ABOUT, run_signal, TXT_GAMES_PLAY, 0},
    {TXT_CK_NAME, TXT_GAMES_CK_ABOUT, checkers_open_solo, TXT_GAMES_VS_PROGRAM, MBG_CHECKERS100},
};
#define NG ((int)(sizeof(k_games) / sizeof(k_games[0])))
#define GY(i) (36 + (i) * 68)
#define IY0 198
#define IH 40
#define NI 3

enum { B_SOLO = 0, B_PAIR = 10, B_ACCEPT = 20, B_REFUSE = 30 };
static ui_btn_t s_btns[NG + NG + 2 * NI];
static int s_n, s_inv[NI];
static uint32_t s_gen;
static uint8_t s_game;

static void draw_invites(void)
{
    s_n = 0;
    for (int i = 0; i < NG; i++) {
        s_btns[s_n++] = (ui_btn_t){{(int16_t)(k_games[i].paired ? 212 : 346), (int16_t)(GY(i) + 8), 126, 46},
                                   k_games[i].solo_label, B_SOLO + i};
        if (k_games[i].paired)
            s_btns[s_n++] = (ui_btn_t){{346, (int16_t)(GY(i) + 8), 126, 46}, TXT_GAMES_WITH_FRIEND, B_PAIR + i};
    }
    lcd_fill_rect(0, IY0 - 24, LCD_W, LCD_H - IY0 + 24, C_BG);
    int rows = 0;
    for (int i = 0; i < GP_INVITES && rows < NI; i++) {
        const gp_invite_t *v = &g_pair.inv[i];
        if (!v->used) continue;
        char n[40];
        int y = IY0 + rows * IH;
        roster_label(&g_comm.peers, v->node, n, sizeof(n));
        gfx_textf(8, y + 2, C_ACCENT, C_BG, 1, 260, "%s", n);
        gfx_textf(8, y + 19, C_FG, C_BG, 1, 260, v->to_all ? TXT_GAMES_INVITES_ALL : TXT_GAMES_INVITES_YOU,
                  k_games[1].name);
        s_inv[rows] = i;
        s_btns[s_n++] = (ui_btn_t){{276, (int16_t)y, 96, IH - 4}, TXT_GAMES_ACCEPT, B_ACCEPT + rows};
        s_btns[s_n++] = (ui_btn_t){{376, (int16_t)y, 96, IH - 4}, TXT_GAMES_REFUSE, B_REFUSE + rows};
        rows++;
    }
    gfx_text(8, IY0 - 22, rows ? TXT_GAMES_INVITATIONS : TXT_GAMES_NO_INVITATIONS, rows ? C_FG : C_DIM,
             C_BG, 1, 0);
    if (g_pair.st == GP_INVITING)
        gfx_text(8, LCD_H - 18, TXT_GAMES_OWN_OPEN, C_DIM, C_BG, 1, 0);
    s_gen = g_pair.gen;
}

void page_games_header(void)
{
    mb_tabs();
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    page_games_header();
    draw_invites();
    for (int i = 0; i < NG; i++) {
        gfx_rect(4, GY(i), LCD_W - 8, 62, C_DIM);
        gfx_text(14, GY(i) + 6, k_games[i].name, C_FG, C_BG, 1, 0);
        /* two lines of description, broken at a space, left of the buttons */
        const char *t = k_games[i].about;
        int cols = k_games[i].paired ? 24 : 40;
        uint16_t at[2];
        int n = text_wrap(t, cols, mb_cell_w, at, 2);
        for (int l = 0; l < n; l++) {
            char b[96]; /* UTF-8 */
            size_t e = l + 1 < n ? at[l + 1] : strlen(t);
            snprintf(b, sizeof(b), "%.*s", (int)(e - at[l]), t + at[l]);
            gfx_text(14, GY(i) + 24 + 17 * l, b, C_DIM, C_BG, 1, cols * 8);
        }
    }
    ui_btn_reset();
    ui_draw_btns(s_btns, s_n);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (g_pair.gen != s_gen) {
        ui_btn_reset();
        draw_invites();
        ui_draw_btns(s_btns, s_n);
    }
}

static void invited(uint32_t node)
{
    if (!node) {
        ui_goto(&page_games);
        return;
    }
    if (gp_invite(&g_pair, node, s_game, mb_ms())) checkers_open_pair();
    else {
        ui_goto(&page_games);
        toast(C_ORANGE, "%s", TXT_GAMES_SEND_FAILED);
    }
}

static void touch(const touch_ev_t *ev)
{
    int tab = mb_tabs_touch(ev);
    if (tab >= 0) {
        mode_open((mb_mode_t)tab);
        return;
    }
    int id = ui_btn_event(s_btns, s_n, ev);
    if (id < 0) return;
    if (id >= B_REFUSE) {
        gp_decline(&g_pair, s_inv[id - B_REFUSE], mb_ms());
    } else if (id >= B_ACCEPT) {
        if (gp_accept(&g_pair, s_inv[id - B_ACCEPT], mb_ms())) checkers_open_pair();
        else toast(C_ORANGE, "%s", TXT_GAMES_FINISH_FIRST);
    } else if (id >= B_PAIR) {
        if (gp_busy(&g_pair)) {
            checkers_open_pair();
            return;
        }
        s_game = k_games[id - B_PAIR].paired;
        people_open(TXT_GAMES_WHO, TXT_GAMES_INVITE_ALL, invited);
    } else {
        k_games[id].solo();
    }
}

const page_t page_games = {"games", enter, NULL, tick, touch};
