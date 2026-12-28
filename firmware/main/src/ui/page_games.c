/* Game mode: the list of games and the invitations received. To add a game:
 * put it in k_games; a paired game also needs its rules in mb.c (gp_rules_t).
 * Four games fill the page. */
#include "board.h"
#include "core/nav.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "ui/page_game.h"

typedef struct {
    const char *name, *about;
    void (*solo)(void);
    const char *solo_label;
    uint8_t paired;         /* MBG_*, 0 = single player only */
    void (*pair)(void);     /* opens the page of the paired game */
} game_def_t;

static void run_signal(void) { ui_goto(&page_game); }
static void run_bricks(void) { ui_goto(&page_bricks); }
static const game_def_t k_games[] = {
    {TXT_GAME_NAME, TXT_GAMES_SR_ABOUT, run_signal, TXT_GAMES_PLAY, 0, NULL},
    {TXT_BB_NAME, TXT_GAMES_BB_ABOUT, run_bricks, TXT_GAMES_PLAY, 0, NULL},
    {TXT_CK_NAME, TXT_GAMES_CK_ABOUT, checkers_open_solo, TXT_GAMES_VS_PROGRAM, MBG_CHECKERS100, checkers_open_pair},
    {TXT_DT_NAME, TXT_GAMES_DT_ABOUT, dots_open_solo, TXT_GAMES_VS_PROGRAM, MBG_DOTS, dots_open_pair},
};
#define NG ((int)(sizeof(k_games) / sizeof(k_games[0])))
#define GY(i) (34 + (i) * 41)
#define GH 38
#define IY0 226
#define IH 40
#define NI 2

static void (*s_last_solo)(void); /* the game started last from this page */

static const game_def_t *game_of(uint8_t id)
{
    for (int i = 0; i < NG; i++)
        if (k_games[i].paired == id) return &k_games[i];
    return game_of(MBG_CHECKERS100); /* a game this version does not have */
}

void games_open_pair(void)
{
    game_of(g_pair.r ? g_pair.r->game : MBG_CHECKERS100)->pair();
}

void games_resume(void)
{
    if (gp_busy(&g_pair) && g_pair.st != GP_INVITING) games_open_pair();
    else if (s_last_solo == run_bricks && bricks_running()) run_bricks(); /* it waits after MODE; BACK ends it */
    else if (s_last_solo == dots_open_solo && dots_solo_running()) dots_open_solo();
    else if (checkers_solo_running()) checkers_open_solo();
    else if (dots_solo_running()) dots_open_solo();
    else ui_goto(&page_games);
}

enum { B_SOLO = 0, B_PAIR = 10, B_ACCEPT = 20, B_REFUSE = 30, B_KEYS = 40 };
static ui_btn_t s_btns[NG + NG + 1 + 2 * NI];
static int s_n, s_inv[NI];
static int s_focus = -1;          /* button chosen with the keys, -1 = none */
static keywatch_t s_keys;
static uint32_t s_gen;
static uint8_t s_game;

static void draw_focus(uint16_t color)
{
    if (s_focus < 0) return;
    const rect_t *r = &s_btns[s_focus].r;
    gfx_rect(r->x - 2, r->y - 2, r->w + 4, r->h + 4, color);
    gfx_rect(r->x - 1, r->y - 1, r->w + 2, r->h + 2, color);
}

static void draw_invites(void)
{
    s_n = 0;
    for (int i = 0; i < NG; i++) {
        s_btns[s_n++] = (ui_btn_t){{(int16_t)(k_games[i].paired ? 212 : 346), (int16_t)(GY(i) + 3), 126, GH - 6},
                                   k_games[i].solo_label, B_SOLO + i};
        if (k_games[i].paired)
            s_btns[s_n++] = (ui_btn_t){{346, (int16_t)(GY(i) + 3), 126, GH - 6}, TXT_GAMES_WITH_FRIEND, B_PAIR + i};
    }
    s_btns[s_n++] = (ui_btn_t){{346, IY0 - 26, 126, 22}, TXT_GAMES_KEYS, B_KEYS};
    lcd_fill_rect(0, IY0 - 28, LCD_W, LCD_H - IY0 + 28, C_BG);
    int rows = 0;
    for (int i = 0; i < GP_INVITES && rows < NI; i++) {
        const gp_invite_t *v = &g_pair.inv[i];
        if (!v->used) continue;
        char n[40];
        int y = IY0 + rows * IH;
        roster_label(&g_comm.peers, v->node, n, sizeof(n));
        gfx_textf(8, y + 2, C_ACCENT, C_BG, 1, 260, "%s", n);
        gfx_textf(8, y + 19, C_FG, C_BG, 1, 260, v->to_all ? TXT_GAMES_INVITES_ALL : TXT_GAMES_INVITES_YOU,
                  game_of(v->game)->name);
        s_inv[rows] = i;
        s_btns[s_n++] = (ui_btn_t){{276, (int16_t)y, 96, IH - 4}, TXT_GAMES_ACCEPT, B_ACCEPT + rows};
        s_btns[s_n++] = (ui_btn_t){{376, (int16_t)y, 96, IH - 4}, TXT_GAMES_REFUSE, B_REFUSE + rows};
        rows++;
    }
    gfx_text(8, IY0 - 22, rows ? TXT_GAMES_INVITATIONS : TXT_GAMES_NO_INVITATIONS, rows ? C_FG : C_DIM,
             C_BG, 1, 0); /* ends before the button at x = 346 */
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
        gfx_rect(4, GY(i), LCD_W - 8, GH, C_DIM);
        gfx_text(14, GY(i) + 3, k_games[i].name, C_FG, C_BG, 1, 0);
        gfx_text(14, GY(i) + 19, k_games[i].about, C_DIM, C_BG, 1, (k_games[i].paired ? 24 : 40) * 8);
    }
    if (s_focus >= s_n) s_focus = -1;
    keys_sync(&s_keys);
    ui_btn_reset();
    ui_draw_btns(s_btns, s_n);
    draw_focus(C_ACCENT);
}

static void invited(uint32_t node)
{
    if (!node) {
        ui_goto(&page_games);
        return;
    }
    if (gp_invite(&g_pair, node, s_game, mb_ms())) games_open_pair();
    else {
        ui_goto(&page_games);
        toast(C_ORANGE, "%s", TXT_GAMES_SEND_FAILED);
    }
}

static void act(int id)
{
    if (id == B_KEYS) {
        keys_open();
    } else if (id >= B_REFUSE) {
        gp_decline(&g_pair, s_inv[id - B_REFUSE], mb_ms());
    } else if (id >= B_ACCEPT) {
        if (gp_accept(&g_pair, s_inv[id - B_ACCEPT], mb_ms())) games_open_pair();
        else toast(C_ORANGE, "%s", TXT_GAMES_FINISH_FIRST);
    } else if (id >= B_PAIR) {
        if (gp_busy(&g_pair)) { /* the game that is on, whichever button */
            games_open_pair();
            return;
        }
        s_game = k_games[id - B_PAIR].paired;
        people_open(TXT_GAMES_WHO, TXT_GAMES_INVITE_ALL, invited);
    } else {
        s_last_solo = k_games[id].solo;
        k_games[id].solo();
    }
}

/* LEFT, UP, DOWN, RIGHT choose a button, ENTER or FIRE presses it */
static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (g_pair.gen != s_gen) {
        draw_focus(C_BG);
        if (s_focus >= 0 && s_btns[s_focus].id >= B_ACCEPT && s_btns[s_focus].id != B_KEYS)
            s_focus = -1; /* another invitation may be in this place now */
        ui_btn_reset();
        draw_invites();
        ui_draw_btns(s_btns, s_n);
        draw_focus(C_ACCENT);
    }
    bool left = keys_pressed(&s_keys, KF_LEFT), right = keys_pressed(&s_keys, KF_RIGHT),
         up = keys_pressed(&s_keys, KF_UP), down = keys_pressed(&s_keys, KF_DOWN),
         enter = keys_pressed(&s_keys, KF_ENTER), fire = keys_pressed(&s_keys, KF_FIRE);
    enter |= fire;
    if (enter && s_focus >= 0) {
        act(s_btns[s_focus].id);
    } else if (left || right || up || down || enter) {
        nav_pt_t at[sizeof(s_btns) / sizeof(s_btns[0])];
        for (int i = 0; i < s_n; i++) at[i] = (nav_pt_t){s_btns[i].r.x, s_btns[i].r.y};
        draw_focus(C_BG);
        s_focus = nav_move(at, s_n, s_focus, right - left, down - up);
        draw_focus(C_ACCENT);
    }
}

static void touch(const touch_ev_t *ev)
{
    int tab = mb_tabs_touch(ev);
    if (tab >= 0) {
        mode_open((mb_mode_t)tab);
        return;
    }
    if (ev->type == TE_DOWN) { /* the frame belongs to the keys */
        draw_focus(C_BG);
        s_focus = -1;
    }
    int id = ui_btn_event(s_btns, s_n, ev);
    if (id >= 0) act(id);
}

const page_t page_games = {"games", enter, NULL, tick, touch};
