/*
 * 100-cell checkers: the board for a game with the program (solo) and with a
 * friend over the radio (pair). Touch: tap a piece, then its destination; a
 * long capture may be tapped square by square. AD keys: UP and DOWN choose,
 * FIRE confirms, BOMB goes back (the keys of SIGNAL RUN).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "core/ckai.h"
#include "hal/worker.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "pico/stdlib.h"

#define CELL 28
#define BX 4
#define BY 35
#define PX 292                     /* side panel */
#define PW (LCD_W - PX - 2)

static bool s_pair;                /* which of the two games is shown */

/* ---------------------------------------------------- game with the program */
static struct {
    ck_game_t g;
    bool on;
    uint8_t me, level;
    ck_move_t last;
    uint32_t t_turn;
} s_solo;
static ckai_job_t s_job;
static bool s_thinking;
static uint16_t s_job_ply;

static void think(void *arg)
{
    ckai_search(arg);
}

static void solo_new(void)
{
    s_job.stop = true; /* an old search ends by itself, its result is ignored */
    ck_game_init(&s_solo.g, CK_WHITE);
    s_solo.me = g_set.ai_colour;
    s_solo.level = g_set.ai_level;
    s_solo.last.n = 0;
    s_solo.on = true;
    s_solo.t_turn = mb_ms();
    s_job_ply = 0xFFFF;
}

bool checkers_solo_running(void)
{
    return s_solo.on && s_solo.g.result == CK_ONGOING && s_solo.g.ply > 0;
}

/* Runs all the time: the program keeps thinking while the user reads the chat. */
void checkers_solo_service(void)
{
    if (s_thinking) {
        if (worker_busy()) return;
        s_thinking = false;
        if (!s_job.stop && s_job.found && s_job_ply == s_solo.g.ply && s_solo.g.b.side != s_solo.me) {
            s_solo.last = s_job.best;
            ck_game_play(&s_solo.g, &s_job.best);
            s_solo.t_turn = mb_ms();
            if (ui_current() == &page_checkers && !s_pair) beep(1500, 40);
        }
        return;
    }
    if (!s_solo.on || s_solo.g.result != CK_ONGOING || s_solo.g.b.side == s_solo.me) return;
    if (mb_ms() - s_solo.t_turn < 500) return; /* let the player see the own move first */
    memset(&s_job, 0, sizeof(s_job));
    s_job.board = s_solo.g.b;
    s_job.now_ms = mb_ms;
    s_job.seed = (uint32_t)time_us_64();
    ckai_level(&s_job, s_solo.level);
    s_job_ply = s_solo.g.ply;
    s_thinking = worker_run(think, &s_job);
}

void checkers_solo_info(void)
{
    printf("solo: %s, move %u, %s%s; last search: depth %d, %lu positions, %lu ms, score %d; core 1 stack free %u\n",
           s_solo.on ? ckai_level_name(s_solo.level) : "off", s_solo.g.ply,
           s_thinking ? "thinking" : s_solo.g.b.side == s_solo.me ? "player to move" : "program to move",
           ck_result_name(s_solo.g.result), s_job.depth, (unsigned long)s_job.nodes,
           (unsigned long)s_job.took_ms, s_job.score, worker_stack_free());
}

/* ------------------------------------------------------------ shown board */
static ck_list_t s_legal;
static uint32_t s_seen;            /* what the screen shows, see stamp() */
static int8_t s_sel = -1;          /* chosen piece */
static uint8_t s_path[CK_MAX_PATH], s_npath; /* squares tapped so far */
static int s_cursor = -1;          /* key control: square under the cursor */
static keywatch_t s_keys;
static uint8_t s_cellbuf[CELL * CELL * 3];
static uint8_t s_drawn[CK_SQ];     /* what each dark square shows */
static bool s_ask_leave;

static const ck_game_t *game(void) { return s_pair ? &g_ck.g : &s_solo.g; }
static uint8_t my_colour(void) { return s_pair ? g_ck.my_colour : s_solo.me; }
static const ck_move_t *last_move(void) { return s_pair ? &g_ck.last : &s_solo.last; }

static bool have_board(void)
{
    return s_pair ? g_ck.started && (g_pair.st == GP_PLAYING || (g_pair.st == GP_OVER && g_pair.ply > 0))
                  : s_solo.on;
}

static bool can_move(void)
{
    if (!have_board() || game()->result != CK_ONGOING || game()->b.side != my_colour()) return false;
    return !s_pair || (g_pair.st == GP_PLAYING && !g_pair.move_open);
}

static uint32_t stamp(void)
{
    return s_pair ? g_pair.gen * 4096u + g_ck.g.ply : s_solo.g.ply * 4u + s_thinking;
}

/* own pieces at the bottom */
static void cell_xy(int sq, int *x, int *y)
{
    int r = ck_row(sq), c = ck_col(sq);
    if (my_colour() == CK_BLACK) { r = 9 - r; c = 9 - c; }
    *x = BX + c * CELL;
    *y = BY + r * CELL;
}

static int square_at(int x, int y)
{
    if (x < BX || y < BY) return -1;
    int c = (x - BX) / CELL, r = (y - BY) / CELL;
    if (r > 9 || c > 9) return -1;
    if (my_colour() == CK_BLACK) { r = 9 - r; c = 9 - c; }
    return ck_square(r, c);
}

/* bits of s_drawn */
enum { D_PIECE = 7, D_LAST = 8, D_CAN = 16, D_SEL = 32, D_TARGET = 64, D_CURSOR = 128 };

static void draw_cell(int sq, uint8_t what)
{
    static const uint8_t k_dark[3] = {0x08, 0x30, 0x14}, k_last[3] = {0x10, 0x50, 0x28};
    static const uint8_t k_wfill[3] = {0xF0, 0xF8, 0xE8}, k_wring[3] = {0x80, 0x90, 0x80};
    static const uint8_t k_bfill[3] = {0x10, 0x10, 0x10}, k_bring[3] = {0xFF, 0xB0, 0x00};
    static const uint8_t k_can[3] = {0x33, 0xFF, 0x66}, k_sel[3] = {0xFF, 0xFF, 0xFF},
                         k_tgt[3] = {0x40, 0xE0, 0xFF};
    int x0, y0;
    cell_xy(sq, &x0, &y0);
    int p = what & D_PIECE;
    bool white = p == CK_WM || p == CK_WK, king = p >= CK_WK;
    const uint8_t *frame = (what & D_SEL) ? k_sel : (what & D_CURSOR) ? k_tgt : (what & D_CAN) ? k_can : NULL;
    uint8_t *o = s_cellbuf;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++, o += 3) {
            const uint8_t *c = (what & D_LAST) ? k_last : k_dark;
            /* doubled coordinates: the centre lies between two pixels */
            int dx = 2 * x - (CELL - 1), dy = 2 * y - (CELL - 1), d2 = dx * dx + dy * dy;
            if (p && d2 <= 22 * 22) {
                c = d2 > 18 * 18 ? (white ? k_wring : k_bring) : (white ? k_wfill : k_bfill);
                if (king && d2 <= 11 * 11) c = white ? k_bfill : k_bring;
                if (king && d2 <= 6 * 6) c = white ? k_wfill : k_bfill;
            } else if (!p && (what & D_TARGET) && d2 <= 9 * 9) {
                c = k_tgt;
            }
            int e = x < y ? x : y, f = CELL - 1 - (x > y ? x : y);
            if (frame && (e < 2 || f < 2)) c = frame;
            memcpy(o, c, 3);
        }
    lcd_begin_window(x0, y0, CELL, CELL);
    lcd_push_bytes(s_cellbuf, sizeof(s_cellbuf));
    lcd_end();
}

/* Moves that fit the squares tapped so far */
static bool fits(const ck_move_t *m)
{
    if (s_sel < 0 || m->path[0] != s_sel) return false;
    for (int i = 0; i < s_npath; i++)
        if (i + 1 >= m->n || m->path[i + 1] != s_path[i]) return false;
    return true;
}

static void draw_board(bool all)
{
    uint8_t want[CK_SQ];
    const ck_game_t *g = game();
    bool mine = can_move();
    memcpy(want, g->b.sq, CK_SQ);
    const ck_move_t *l = last_move();
    if (l->n) {
        want[l->path[0]] |= D_LAST;
        want[ck_end(l)] |= D_LAST;
    }
    if (mine)
        for (int i = 0; i < s_legal.n; i++) {
            const ck_move_t *m = &s_legal.m[i];
            if (s_sel < 0) want[m->path[0]] |= D_CAN;
            else if (fits(m)) {
                want[ck_end(m)] |= D_TARGET;
                if (s_npath + 1 < m->n) want[m->path[s_npath + 1]] |= D_TARGET;
            }
        }
    if (mine && s_sel >= 0) want[s_sel] |= D_SEL;
    for (int i = 0; i < s_npath; i++) want[s_path[i]] |= D_SEL;
    if (mine && s_cursor >= 0) want[s_cursor] |= D_CURSOR;
    for (int s = 0; s < CK_SQ; s++)
        if (all || want[s] != s_drawn[s]) {
            draw_cell(s, want[s]);
            s_drawn[s] = want[s];
        }
}

/* ------------------------------------------------------------- side panel */
enum { B_NEW = 1, B_LEVEL, B_COLOUR, B_SYNC, B_LEAVE, B_LEAVE_YES, B_LEAVE_NO, B_WHITE, B_BLACK, B_CANCEL,
       B_AGAIN, B_CLOSE };
static ui_btn_t s_btns[4];
static int s_nb;

static void btn(int id, const char *label, int slot) /* slots from the bottom */
{
    s_btns[s_nb++] = (ui_btn_t){{PX, (int16_t)(LCD_H - 6 - 40 * (slot + 1)), PW, 36}, label, id};
}

static int s_py;
static void line(uint16_t c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void line(uint16_t c, const char *fmt, ...)
{
    static char t[192]; /* UTF-8 */
    uint16_t at[3];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(t, sizeof(t), fmt, ap);
    va_end(ap);
    int n = text_wrap(t, PW / 8, mb_cell_w, at, 3);
    for (int i = 0; i < n; i++, s_py += 17) {
        static char part[96];
        size_t b = i + 1 < n ? at[i + 1] : strlen(t);
        snprintf(part, sizeof(part), "%.*s", (int)(b - at[i]), t + at[i]);
        gfx_text(PX, s_py, part, c, C_BG, 1, PW);
    }
    s_py += 3;
}

static const char *you_play(int c) { return c == CK_WHITE ? TXT_CK_YOU_WHITE : TXT_CK_YOU_BLACK; }

/* Screen texts; the USB console keeps ckai_level_name() and ck_result_name() */
static const char *level_text(int level)
{
    static const char *const k[] = {TXT_CK_LEVEL_EASY, TXT_CK_LEVEL_MEDIUM, TXT_CK_LEVEL_HARD};
    _Static_assert(sizeof(k) / sizeof(k[0]) == CKAI_LEVELS, "a label for every level");
    return level >= 0 && level < CKAI_LEVELS ? k[level] : "?";
}

static const char *draw_text(ck_result_t r)
{
    switch (r) {
    case CK_DRAW_REPEAT: return TXT_CK_DRAW_REPEAT;
    case CK_DRAW_25: return TXT_CK_DRAW_25;
    case CK_DRAW_16: return TXT_CK_DRAW_16;
    case CK_DRAW_5: return TXT_CK_DRAW_5;
    default: return TXT_CK_DRAW;
    }
}

const char *mb_reason_text(uint8_t reason)
{
    switch (reason) {
    case MBR_DECLINED: return TXT_CK_R_DECLINED;
    case MBR_BUSY: return TXT_CK_R_BUSY;
    case MBR_TAKEN: return TXT_CK_R_TAKEN;
    case MBR_UNSUPPORTED: return TXT_CK_R_UNSUPPORTED;
    case MBR_CANCELLED: return TXT_CK_R_CANCELLED;
    case MBR_RESIGN: return TXT_CK_R_RESIGN;
    case MBR_FINISHED: return TXT_CK_R_FINISHED;
    case MBR_DRAW: return TXT_CK_R_DRAW;
    case MBR_TIMEOUT: return TXT_CK_R_TIMEOUT;
    case MBR_DESYNC: return TXT_CK_R_DESYNC;
    case MBR_NO_SESSION: return TXT_CK_R_NO_SESSION;
    default: return TXT_CK_R_CLOSED;
    }
}

static void counts(void)
{
    int n[2] = {0, 0};
    const ck_game_t *g = game();
    for (int s = 0; s < CK_SQ; s++)
        if (g->b.sq[s]) n[CK_IS(g->b.sq[s], CK_BLACK)]++;
    line(C_DIM, TXT_CK_COUNTS, n[0], n[1]);
    if (last_move()->n)
        line(C_DIM, TXT_CK_LAST, last_move()->path[0] + 1, last_move()->cap ? 'x' : '-',
             ck_end(last_move()) + 1);
}

static void result_line(void)
{
    ck_result_t r = game()->result;
    if (r == CK_ONGOING) return;
    if (ck_is_draw(r)) line(C_ACCENT, "%s", draw_text(r));
    else if ((r == CK_WHITE_WINS) == (my_colour() == CK_WHITE)) line(C_GREEN, "%s", TXT_CK_YOU_WIN);
    else line(C_RED, "%s", TXT_CK_YOU_LOSE);
}

static void panel_solo(void)
{
    line(C_FG, "%s", TXT_CK_WITH_PROGRAM);
    line(C_DIM, "%s", you_play(s_solo.me));
    if (s_solo.g.result != CK_ONGOING) result_line();
    else if (s_solo.g.b.side == s_solo.me)
        line(C_ACCENT, "%s", s_legal.n && s_legal.m[0].cap ? TXT_CK_MUST_CAPTURE : TXT_CK_YOUR_TURN);
    else line(C_FG, "%s", TXT_CK_THINKING);
    counts();
    btn(B_LEVEL, level_text(g_set.ai_level), 2);
    btn(B_COLOUR, g_set.ai_colour == CK_WHITE ? TXT_CK_PLAY_WHITE : TXT_CK_PLAY_BLACK, 1);
    btn(B_NEW, TXT_CK_NEW_GAME, 0);
}

static void panel_pair(void)
{
    if (g_pair.peer == MTC_BROADCAST) {
        line(C_FG, "%s", TXT_CK_WITH_ALL);
    } else {
        char n[40];
        roster_label(&g_comm.peers, g_pair.peer, n, sizeof(n));
        line(C_FG, TXT_CK_WITH, n);
    }
    switch (g_pair.st) {
    case GP_INVITING:
        line(C_ACCENT, "%s", TXT_CK_INVITED);
        btn(B_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_SEATING:
        line(C_ACCENT, "%s", TXT_CK_SEATING);
        btn(B_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_CHOOSING:
        line(C_ACCENT, "%s", TXT_CK_CHOOSE);
        btn(B_WHITE, TXT_CK_WHITE, 2);
        btn(B_BLACK, TXT_CK_BLACK, 1);
        btn(B_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_WAIT_START:
        line(C_ACCENT, "%s", TXT_CK_ACCEPTED);
        btn(B_CANCEL, TXT_CK_CANCEL, 0);
        break;
    case GP_PLAYING:
        line(C_DIM, "%s", you_play(g_ck.my_colour));
        if (g_pair.stalled) line(C_RED, "%s", TXT_CK_NO_ANSWER);
        else if (g_pair.move_open) line(C_FG, "%s", g_pair.retries ? TXT_CK_SENDING_AGAIN : TXT_CK_SENDING);
        else if (game()->b.side == g_ck.my_colour)
            line(C_ACCENT, "%s", s_legal.n && s_legal.m[0].cap ? TXT_CK_MUST_CAPTURE : TXT_CK_YOUR_TURN);
        else line(C_FG, "%s", TXT_CK_WAITING);
        counts();
        if (s_ask_leave) {
            line(C_ORANGE, "%s", TXT_CK_ASK_GIVE_UP);
            btn(B_LEAVE_YES, TXT_CK_YES_GIVE_UP, 1);
            btn(B_LEAVE_NO, TXT_CK_NO_PLAY_ON, 0);
        } else {
            btn(B_SYNC, TXT_CK_SYNC, 1);
            btn(B_LEAVE, TXT_CK_GIVE_UP, 0);
        }
        break;
    default:
        if (g_pair.reason == MBR_FINISHED) result_line();
        else if (g_pair.reason == MBR_RESIGN && g_pair.by_peer) line(C_GREEN, "%s", TXT_CK_WIN_GAVE_UP);
        else if (g_pair.reason == MBR_RESIGN) line(C_RED, "%s", TXT_CK_GAVE_UP);
        else line(C_ORANGE, TXT_CK_GAME_OVER, mb_reason_text(g_pair.reason));
        if (have_board()) counts();
        if (g_pair.peer != MTC_BROADCAST && g_pair.peer) btn(B_AGAIN, TXT_CK_PLAY_AGAIN, 1);
        btn(B_CLOSE, TXT_CK_CLOSE, 0);
        break;
    }
}

static void draw_panel(void)
{
    lcd_fill_rect(PX, BY, PW, LCD_H - BY, C_BG);
    s_py = BY;
    s_nb = 0;
    ui_btn_reset();
    if (s_pair) panel_pair();
    else panel_solo();
    ui_draw_btns(s_btns, s_nb);
}

static void draw_empty_board(void)
{
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 10; c++)
            if (((r + c) & 1) == 0)
                lcd_fill_rect(BX + c * CELL, BY + r * CELL, CELL, CELL, RGB565(0x70, 0x90, 0x78));
    gfx_rect(BX - 1, BY - 1, 10 * CELL + 2, 10 * CELL + 2, C_DIM);
}

static bool s_board_shown;
static void refresh(bool all)
{
    bool show = have_board();
    s_seen = stamp();
    if (show) ck_moves(&game()->b, &s_legal);
    else s_legal.n = 0;
    if (all || show != s_board_shown) {
        lcd_fill_rect(0, BY - 1, PX - 2, LCD_H - BY + 1, C_BG);
        draw_empty_board();
        s_board_shown = show;
        all = true;
        if (!show) {
            for (int s = 0; s < CK_SQ; s++) draw_cell(s, CK_EMPTY);
        }
    }
    if (show) draw_board(all);
    draw_panel();
}

static void deselect(void)
{
    s_sel = -1;
    s_npath = 0;
}

void page_checkers_header(void)
{
    mb_header(TXT_CK_NAME);
}

static void enter(void)
{
    if (!s_pair && !s_solo.on) solo_new();
    deselect();
    s_cursor = -1;
    s_ask_leave = false;
    keys_sync(&s_keys);
    lcd_fill_screen(C_BG);
    page_checkers_header();
    refresh(true);
}

void checkers_open_solo(void)
{
    s_pair = false;
    ui_goto(&page_checkers);
}

void checkers_open_pair(void)
{
    s_pair = true;
    ui_goto(&page_checkers);
}

static void play(const ck_move_t *m)
{
    ck_move_t mv = *m; /* the list is rebuilt below */
    deselect();
    s_cursor = -1;
    if (s_pair) {
        ckpair_play(&g_ck, &g_pair, &mv, mb_ms());
    } else {
        s_solo.last = mv;
        ck_game_play(&s_solo.g, &mv);
        s_solo.t_turn = mb_ms();
    }
    beep(1000, 25);
    refresh(false);
}

/* A square was chosen by touch or with the keys */
static void choose(int sq)
{
    if (!can_move() || sq < 0) return;
    bool own = CK_IS(game()->b.sq[sq], my_colour()) && s_npath == 0;
    if (own) {
        bool movable = false;
        for (int i = 0; i < s_legal.n; i++) movable |= s_legal.m[i].path[0] == sq;
        bool again = s_sel == sq;
        deselect();
        if (movable && !again) s_sel = (int8_t)sq;
        else if (!movable) beep(300, 60);
        draw_board(false);
        return;
    }
    if (s_sel < 0) return;
    /* the end of exactly one move: play it */
    const ck_move_t *hit = NULL;
    int ends = 0, next = 0;
    for (int i = 0; i < s_legal.n; i++) {
        const ck_move_t *m = &s_legal.m[i];
        if (!fits(m)) continue;
        if (ck_end(m) == sq) { hit = m; ends++; }
        if (s_npath + 1 < m->n && m->path[s_npath + 1] == sq) next++;
    }
    if (ends == 1) {
        play(hit);
    } else if (next > 0) { /* several ways: follow the route step by step */
        s_path[s_npath++] = (uint8_t)sq;
        for (int i = 0; i < s_legal.n; i++)
            if (fits(&s_legal.m[i]) && s_legal.m[i].n == s_npath + 1) {
                play(&s_legal.m[i]);
                return;
            }
        draw_board(false);
    } else {
        deselect();
        draw_board(false);
    }
}

/* Keys: step through the squares that make sense now */
static void cursor_step(int dir)
{
    uint8_t opt[CK_MAX_MOVES];
    int n = 0, at = -1;
    for (int i = 0; i < s_legal.n; i++) {
        const ck_move_t *m = &s_legal.m[i];
        int sq = s_sel < 0 ? m->path[0] : fits(m) ? ck_end(m) : -1;
        bool dup = sq < 0;
        for (int k = 0; k < n; k++) dup |= opt[k] == sq;
        if (!dup) opt[n++] = (uint8_t)sq;
    }
    if (!n) return;
    for (int k = 0; k < n; k++)
        if (opt[k] == s_cursor) at = k;
    s_cursor = opt[at < 0 ? 0 : (at + dir + n) % n];
    draw_board(false);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (stamp() != s_seen) {
        if (!can_move()) { deselect(); s_cursor = -1; }
        refresh(false);
    }
    bool up = keys_pressed(&s_keys, GF_UP), down = keys_pressed(&s_keys, GF_DOWN),
         fire = keys_pressed(&s_keys, GF_FIRE), bomb = keys_pressed(&s_keys, GF_BOMB);
    if (!can_move()) return;
    if (up || down) cursor_step(up ? -1 : 1);
    if (fire && s_cursor >= 0) {
        int sq = s_cursor;
        s_cursor = -1;
        choose(sq);
        if (s_sel >= 0) cursor_step(1);
    }
    if (bomb && (s_sel >= 0 || s_cursor >= 0)) {
        deselect();
        s_cursor = -1;
        draw_board(false);
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_games); /* both games stay as they are */
        return;
    }
    uint32_t ms = mb_ms();
    switch (ui_btn_event(s_btns, s_nb, ev)) {
    case B_NEW: solo_new(); deselect(); refresh(true); return;
    case B_LEVEL:
        g_set.ai_level = (uint8_t)((g_set.ai_level + 1) % CKAI_LEVELS);
        s_solo.level = g_set.ai_level;
        draw_panel();
        return;
    case B_COLOUR: /* takes effect with the next game */
        g_set.ai_colour ^= 1;
        if (s_solo.g.ply == 0) { solo_new(); refresh(true); }
        else { draw_panel(); toast(C_FG, "%s", TXT_CK_NEXT_GAME); }
        return;
    case B_SYNC: gp_sync(&g_pair); toast(C_FG, "%s", TXT_CK_ASKING); return;
    case B_LEAVE: s_ask_leave = true; draw_panel(); return;
    case B_LEAVE_NO: s_ask_leave = false; draw_panel(); return;
    case B_LEAVE_YES: s_ask_leave = false; gp_leave(&g_pair, MBR_RESIGN, ms); return;
    case B_WHITE: gp_start(&g_pair, CK_WHITE, ms); refresh(true); return;
    case B_BLACK: gp_start(&g_pair, CK_BLACK, ms); refresh(true); return;
    case B_CANCEL: gp_leave(&g_pair, MBR_CANCELLED, ms); gp_leave(&g_pair, 0, ms); ui_goto(&page_games); return;
    case B_CLOSE: gp_leave(&g_pair, 0, ms); ui_goto(&page_games); return;
    case B_AGAIN: {
        uint32_t peer = g_pair.peer;
        gp_leave(&g_pair, 0, ms);
        if (!gp_invite(&g_pair, peer, MBG_CHECKERS100, ms)) toast(C_ORANGE, "%s", TXT_CK_INVITE_FAILED);
        refresh(true);
        return;
    }
    }
    if (ev->type == TE_DOWN) {
        int sq = square_at(ev->x, ev->y);
        if (sq >= 0) { s_cursor = -1; choose(sq); }
    }
}

const page_t page_checkers = {"checkers", enter, NULL, tick, touch};
