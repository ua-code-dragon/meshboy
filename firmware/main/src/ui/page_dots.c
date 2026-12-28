/*
 * Dots: the board for a game with the program (solo) and with a friend over the
 * radio (pair). Touch: tap a free point to choose it, tap it again to put the
 * dot. Keys (core/keymap.h): LEFT, UP, DOWN, RIGHT move the choice, ENTER or
 * FIRE puts the dot, BOMB drops the choice, or goes back. A captured area is
 * shaded in the colour of the side that took it, over the smallest polygon of
 * its dots.
 */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "pico/stdlib.h"
#include "ui/gpanel.h"

#define CELL 23                    /* between two points */
#define BX 8
#define BY 38

static bool s_pair;                /* which of the two games is shown */

/* ---------------------------------------------------- game with the program */
static struct {
    dt_game_t g;
    bool on;
    uint8_t me, level;
    uint32_t t_turn;
} s_solo;
static uint32_t s_ai_us;           /* time of the last program move */

static void solo_new(void)
{
    dt_init(&s_solo.g, DT_SIDE_RED);
    s_solo.me = g_set.ai_colour;
    s_solo.level = g_set.ai_level;
    s_solo.on = true;
    s_solo.t_turn = mb_ms();
}

bool dots_solo_running(void)
{
    return s_solo.on && s_solo.g.result == DT_ONGOING && s_solo.g.ply > 0;
}

/* Runs all the time, like the checkers program. A move takes milliseconds, so
 * it runs here on core 0. */
void dots_solo_service(void)
{
    if (!s_solo.on || s_solo.g.result != DT_ONGOING || s_solo.g.side == s_solo.me) return;
    if (mb_ms() - s_solo.t_turn < 500) return; /* let the player see the own move first */
    uint64_t t = time_us_64();
    int m = dt_ai(&s_solo.g, s_solo.level, (uint32_t)t);
    s_ai_us = (uint32_t)(time_us_64() - t);
    dt_play(&s_solo.g, m);
    s_solo.t_turn = mb_ms();
    if (ui_current() == &page_dots && !s_pair) beep(1500, 40);
}

void dots_info(void)
{
    printf("dots solo: %s, move %u, red %u, blue %u, %s; last program move %lu us\n",
           s_solo.on ? (s_solo.level == 0 ? "EASY" : s_solo.level == 1 ? "MEDIUM" : "HARD") : "off",
           s_solo.g.ply, s_solo.g.score[0], s_solo.g.score[1], dt_result_name(s_solo.g.result),
           (unsigned long)s_ai_us);
}

/* ------------------------------------------------------------ shown board */
static int s_sel = -1;             /* chosen point */
static keywatch_t s_keys;
static uint32_t s_seen;            /* what the screen shows, see stamp() */
static uint32_t s_drawn[DT_PTS];   /* what each cell shows, see look() */
static uint8_t s_in[2][DT_PTS];    /* corner of an area of this colour */
static uint8_t s_sq[(DT_N - 1) * (DT_N - 1)]; /* shading of each square between four points */
static bool s_board_shown;

static const dt_game_t *game(void) { return s_pair ? &g_dt.g : &s_solo.g; }
static uint8_t my_colour(void) { return s_pair ? g_dt.my_colour : s_solo.me; }

static bool have_board(void)
{
    return s_pair ? g_dt.started && (g_pair.st == GP_PLAYING || (g_pair.st == GP_OVER && g_pair.ply > 0))
                  : s_solo.on;
}

static bool can_move(void)
{
    if (!have_board() || game()->result != DT_ONGOING || game()->side != my_colour()) return false;
    return !s_pair || (g_pair.st == GP_PLAYING && !g_pair.move_open);
}

static uint32_t stamp(void)
{
    return s_pair ? g_pair.gen * 4096u + g_dt.g.ply : s_solo.g.ply;
}

/* The shading: a point is a corner of an area if it is in the area, or a live
 * dot of the same colour next to it. A square with four such corners is shaded
 * whole, with three the triangle between them. */
static uint8_t square(int c, int a, int b, int cc, int d)
{
    int n = s_in[c][a] + s_in[c][b] + s_in[c][cc] + s_in[c][d];
    if (n == 4) return 1;
    if (n < 3) return 0;
    return !s_in[c][a] ? 2 : !s_in[c][b] ? 3 : !s_in[c][cc] ? 4 : 5; /* the corner left out */
}

static void areas(const dt_game_t *g)
{
    for (int q = 0; q < DT_PTS; q++) {
        int o = dt_owner(g->p[q]), x = q % DT_N, y = q / DT_N;
        s_in[0][q] = o == 0;
        s_in[1][q] = o == 1;
        if (g->p[q] == DT_RED || g->p[q] == DT_BLUE) {
            int c = g->p[q] - DT_RED;
            s_in[c][q] = (x > 0 && dt_owner(g->p[q - 1]) == c) || (x < DT_N - 1 && dt_owner(g->p[q + 1]) == c) ||
                         (y > 0 && dt_owner(g->p[q - DT_N]) == c) || (y < DT_N - 1 && dt_owner(g->p[q + DT_N]) == c);
        }
    }
    for (int y = 0; y < DT_N - 1; y++)
        for (int x = 0; x < DT_N - 1; x++) {
            int a = y * DT_N + x;
            uint8_t r = square(0, a, a + 1, a + DT_N, a + DT_N + 1), b = square(1, a, a + 1, a + DT_N, a + DT_N + 1);
            s_sq[y * (DT_N - 1) + x] = r == 1 || (r && b != 1) ? r : b ? (uint8_t)(b | 8) : 0;
        }
}

/* bits: 0-2 state, 3-18 shading of the four squares around (NW NE SW SE), 19 last, 20 chosen */
static uint32_t look(int q)
{
    const int w = DT_N - 1;
    int x = q % DT_N, y = q / DT_N;
    uint32_t k = game()->p[q];
    k |= (uint32_t)(x > 0 && y > 0 ? s_sq[(y - 1) * w + x - 1] : 0) << 3;
    k |= (uint32_t)(x < w && y > 0 ? s_sq[(y - 1) * w + x] : 0) << 7;
    k |= (uint32_t)(x > 0 && y < w ? s_sq[y * w + x - 1] : 0) << 11;
    k |= (uint32_t)(x < w && y < w ? s_sq[y * w + x] : 0) << 15;
    if (game()->last == q) k |= 1u << 19;
    if (s_sel == q && can_move()) k |= 1u << 20;
    return k;
}

/* Light: white paper with light blue lines. Dark: the green of the other
 * screens. Colours of a side: red, blue. */
typedef struct {
    uint8_t paper[3], line[3];
    uint8_t fill[2][3], fline[2][3];  /* a captured area and the lines in it */
    uint8_t dot[2][3], taken[2][3];   /* taken: a captured dot */
    uint8_t last[3], sel[3];
} paper_t;
static const paper_t k_paper[2] = {
    {{0xFF, 0xFF, 0xFF}, {0xA0, 0xD0, 0xF4},
     {{0xFF, 0xD4, 0xCC}, {0xC8, 0xD4, 0xFF}}, {{0xF4, 0xAC, 0xA0}, {0x98, 0xAC, 0xF0}},
     {{0xE0, 0x20, 0x10}, {0x10, 0x40, 0xD0}}, {{0xE0, 0x70, 0x64}, {0x60, 0x80, 0xE0}},
     {0x20, 0x20, 0x20}, {0xFF, 0x90, 0x00}},
    {{0x00, 0x00, 0x00}, {0x14, 0x4C, 0x24},
     {{0x50, 0x10, 0x0C}, {0x0C, 0x20, 0x58}}, {{0x78, 0x24, 0x1C}, {0x1C, 0x38, 0x80}},
     {{0xFF, 0x44, 0x30}, {0x40, 0x9C, 0xFF}}, {{0x90, 0x34, 0x2C}, {0x2C, 0x58, 0x98}},
     {0xFF, 0xFF, 0xFF}, {0xFF, 0xB0, 0x00}},
};

static void draw_cell(int q, uint32_t k)
{
    const paper_t *l = &k_paper[g_set.board_dark != 0];
    const int h = CELL / 2;
    int x = q % DT_N, y = q / DT_N, st = (int)(k & 7);
    static uint8_t row[CELL * 3]; /* sent row by row: little RAM */
    lcd_begin_window(BX + x * CELL, BY + y * CELL, CELL, CELL);
    for (int py = 0; py < CELL; py++) {
        uint8_t *o = row;
        for (int px = 0; px < CELL; px++, o += 3) {
            int dx = px - h, dy = py - h, d2 = dx * dx + dy * dy;
            /* the square of this quarter of the cell, and the pixel in it */
            int sq = (int)(k >> (3 + 4 * ((dy > 0) * 2 + (dx > 0)))) & 15;
            int u = dx > 0 ? dx : CELL + dx, v = dy > 0 ? dy : CELL + dy;
            bool fill = false;
            switch (sq & 7) {
            case 1: fill = true; break;
            case 2: fill = u + v >= CELL; break; /* without the top left corner */
            case 3: fill = u <= v; break;        /* top right */
            case 4: fill = u >= v; break;        /* bottom left */
            case 5: fill = u + v <= CELL; break; /* bottom right */
            }
            bool on_line = (dy == 0 && (dx < 0 ? x > 0 : dx > 0 ? x < DT_N - 1 : true)) ||
                           (dx == 0 && (dy < 0 ? y > 0 : dy > 0 ? y < DT_N - 1 : true));
            const uint8_t *c = fill ? (on_line ? l->fline[sq >> 3] : l->fill[sq >> 3]) : on_line ? l->line : l->paper;
            if ((st == DT_RED || st == DT_BLUE) && d2 <= 42) c = l->dot[st - DT_RED];
            else if (st >= DT_RED_TAKEN && d2 <= 13) c = l->taken[st - DT_RED_TAKEN];
            if ((k >> 19 & 1) && d2 >= 64 && d2 <= 90) c = l->last;
            if (k >> 20 & 1) {
                int e = px < py ? px : py, f = CELL - 1 - (px > py ? px : py);
                if (e < 2 || f < 2) c = l->sel;
                else if (d2 >= 26 && d2 <= 42) c = l->dot[my_colour()];
            }
            memcpy(o, c, 3);
        }
        lcd_push_bytes(row, sizeof(row));
    }
    lcd_end();
}

static void draw_board(bool all)
{
    areas(game());
    for (int q = 0; q < DT_PTS; q++) {
        uint32_t k = look(q);
        if (all || k != s_drawn[q]) {
            draw_cell(q, k);
            s_drawn[q] = k;
        }
    }
}

static int point_at(int x, int y)
{
    if (x < BX || y < BY) return -1;
    int c = (x - BX) / CELL, r = (y - BY) / CELL;
    return c < DT_N && r < DT_N ? r * DT_N + c : -1;
}

/* ------------------------------------------------------------- side panel */
enum { B_NEW = GPB_GAME, B_LEVEL, B_COLOUR, B_PASS };

static const char *you_play(int c) { return c == DT_SIDE_RED ? TXT_DT_YOU_RED : TXT_DT_YOU_BLUE; }

static const char *turn_text(void)
{
    return game()->last == DT_PASS ? TXT_DT_PASSED : TXT_DT_YOUR_TURN;
}

static void score(void)
{
    gpanel_line(C_DIM, TXT_DT_SCORE, game()->score[DT_SIDE_RED], game()->score[DT_SIDE_BLUE]);
}

static void result_line(void)
{
    dt_result_t r = game()->result;
    if (r == DT_ONGOING) return;
    if (r == DT_DRAW) gpanel_line(C_ACCENT, "%s", TXT_CK_DRAW);
    else if ((r == DT_RED_WINS) == (my_colour() == DT_SIDE_RED)) gpanel_line(C_GREEN, "%s", TXT_CK_YOU_WIN);
    else gpanel_line(C_RED, "%s", TXT_CK_YOU_LOSE);
}

static void panel_solo(void)
{
    gpanel_line(C_FG, "%s", TXT_CK_WITH_PROGRAM);
    gpanel_line(C_DIM, "%s", you_play(s_solo.me));
    if (s_solo.g.result != DT_ONGOING) result_line();
    else if (s_solo.g.side == s_solo.me) gpanel_line(C_ACCENT, "%s", turn_text());
    else gpanel_line(C_FG, "%s", TXT_CK_THINKING);
    score();
    if (can_move()) gpanel_btn(B_PASS, TXT_DT_PASS, 3);
    gpanel_btn(B_LEVEL, gpanel_level(g_set.ai_level), 2);
    gpanel_btn(B_COLOUR, g_set.ai_colour == DT_SIDE_RED ? TXT_DT_PLAY_RED : TXT_DT_PLAY_BLUE, 1);
    gpanel_btn(B_NEW, TXT_CK_NEW_GAME, 0);
}

static void draw_panel(void)
{
    gpanel_begin();
    if (s_pair) {
        const gpanel_pair_t p = {
            .game = MBG_DOTS, .colour = {TXT_DT_RED, TXT_DT_BLUE}, .you_play = you_play(g_dt.my_colour),
            .my_turn = g_dt.g.side == g_dt.my_colour, .turn = turn_text(), .board = have_board(),
            .info = score, .result = result_line, .extra_id = B_PASS, .extra = TXT_DT_PASS,
        };
        gpanel_pair(&p);
    } else {
        panel_solo();
    }
    gpanel_end();
}

static void refresh(bool all)
{
    bool show = have_board();
    s_seen = stamp();
    if (all || show != s_board_shown) {
        /* the sheet is a little larger than the points */
        lcd_fill_rect(0, GPANEL_Y - 1, GPANEL_X - 2, LCD_H - GPANEL_Y + 1, C_BG);
        lcd_fill_rect(BX - 4, BY - 4, DT_N * CELL + 8, DT_N * CELL + 8, g_set.board_dark ? C_BG : C_WHITE);
        s_board_shown = show;
        all = true;
        if (!show)
            for (int q = 0; q < DT_PTS; q++) draw_cell(q, 0); /* the grid alone */
    }
    if (show) draw_board(all);
    draw_panel();
}

void page_dots_header(void)
{
    gpanel_header(TXT_DT_NAME);
}

static void enter(void)
{
    if (!s_pair && !s_solo.on) solo_new();
    s_sel = -1;
    gpanel_reset();
    keys_sync(&s_keys);
    lcd_fill_screen(C_BG);
    page_dots_header();
    refresh(true);
}

void dots_open_solo(void)
{
    s_pair = false;
    ui_goto(&page_dots);
}

void dots_open_pair(void)
{
    s_pair = true;
    ui_goto(&page_dots);
}

static void play(int m)
{
    s_sel = -1;
    if (s_pair) {
        dtpair_play(&g_dt, &g_pair, m, mb_ms());
    } else {
        dt_play(&s_solo.g, m);
        s_solo.t_turn = mb_ms();
    }
    beep(1000, 25);
    refresh(false);
}

/* A point was chosen by touch or with the keys: the second time it is played */
static void choose(int q)
{
    if (!can_move() || q < 0) return;
    if (q == s_sel && dt_legal(game(), q)) {
        play(q);
        return;
    }
    s_sel = dt_legal(game(), q) ? q : -1;
    if (s_sel < 0) beep(300, 60);
    draw_board(false);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (stamp() != s_seen) { /* a move came: the chosen point may be taken now */
        if (!can_move() || (s_sel >= 0 && !dt_legal(game(), s_sel))) s_sel = -1;
        refresh(false);
    }
    bool left = keys_pressed(&s_keys, KF_LEFT), right = keys_pressed(&s_keys, KF_RIGHT),
         up = keys_pressed(&s_keys, KF_UP), down = keys_pressed(&s_keys, KF_DOWN),
         enter = keys_pressed(&s_keys, KF_ENTER), fire = keys_pressed(&s_keys, KF_FIRE);
    if (keys_pressed(&s_keys, KF_BOMB)) { /* drops the chosen point; without one it goes back */
        if (s_sel < 0) {
            ui_goto(&page_games);
            return;
        }
        s_sel = -1;
        draw_board(false);
    }
    if (!can_move()) return;
    enter |= fire;
    bool shown = s_sel >= 0;
    if (left || right || up || down || (enter && !shown)) { /* the first ENTER only shows where the keys are */
        int q = shown ? s_sel : game()->last < DT_PTS ? game()->last : 5 * DT_N + 5;
        int x = q % DT_N + right - left, y = q / DT_N + down - up;
        s_sel = ((y + DT_N) % DT_N) * DT_N + (x + DT_N) % DT_N; /* the keys may stop on taken points */
        draw_board(false);
    }
    if (enter && shown) {
        if (dt_legal(game(), s_sel)) play(s_sel);
        else beep(300, 60);
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_games); /* both games stay as they are */
        return;
    }
    int id = gpanel_event(ev);
    switch (id) {
    case -1: break;
    case B_NEW: solo_new(); s_sel = -1; refresh(true); return;
    case B_LEVEL:
        g_set.ai_level = (uint8_t)((g_set.ai_level + 1) % DT_LEVELS);
        s_solo.level = g_set.ai_level;
        draw_panel();
        return;
    case B_COLOUR: /* takes effect with the next game */
        g_set.ai_colour ^= 1;
        if (s_solo.g.ply == 0) { solo_new(); refresh(true); }
        else { draw_panel(); toast(C_FG, "%s", TXT_CK_NEXT_GAME); }
        return;
    case B_PASS: if (can_move()) play(DT_PASS); return;
    default:
        switch (gpanel_pair_touch(id, MBG_DOTS)) {
        case GPA_PANEL: draw_panel(); break;
        case GPA_ALL: refresh(true); break;
        default: break;
        }
        return;
    }
    if (ev->type == TE_DOWN) choose(point_at(ev->x, ev->y));
}

const page_t page_dots = {"dots", enter, NULL, tick, touch};
