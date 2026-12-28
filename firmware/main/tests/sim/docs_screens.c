/*
 * Pictures for the documentation: `make screens` in the repository root.
 *
 * Drives the main firmware in the UI simulation (sim_main.c) like a person and
 * writes screenshots and animations to docs/sim-screens/<language>/. The pages,
 * the games and the radio protocol are the code of the firmware; the display,
 * the controls and the radios are simulated. Added to the picture: only the
 * ring in the animations that shows the finger.
 *
 * The games are played by small players below. They look ahead with the rules
 * of the game itself, and touch or press only what a person could.
 */
#define main sim_tests_main
#include "sim_main.c"
#undef main
#include "core/ckai.h"
#include "gif.h"

#ifdef MB_LANG_UK
#define T(en, uk) uk
#else
#define T(en, uk) en
#endif

extern void *g_worker_arg;
#define ME 0x90E9A120u
#define FRIEND 0x8FCF2EA0u

static void check(int cond, const char *what)
{
    if (cond) return;
    fprintf(stderr, "docs_screens: %s\n", what);
    exit(1);
}

/* ------------------------------------------------- a third Meshboy nearby */
static fradio_t s_rc;
static comm_t s_fe;
static void e_write(void *c, const uint8_t *d, size_t n) { (void)c; fr_write(&s_rc, d, n); }
static void e_rx(void *c, const uint8_t *d, size_t n) { (void)c; comm_rx(&s_fe, d, n, mb_ms()); }
static void third_begin(void)
{
    static const comm_hooks_t none;
    fr_init(&s_rc, &s_air, 0x7C4F11B8, "Meshtastic 11b8", e_rx, NULL);
    comm_init(&s_fe, e_write, &none, 777);
    comm_set_nick(&s_fe, T("Sofiia", "Софія"));
    mtc_start(&s_fe.mt, 0);
}

/* ------------------------------------------------------------- pictures */
static void still(const char *name)
{
    char p[300];
    snprintf(p, sizeof(p), "%s/%s.ppm", g_out, name);
    sim_dump_ppm(p);
}

#define FRAME_MS 40            /* one frame of SIGNAL RUN, two of the brick breaker */
static gif_t s_gif;
static bool s_rec, s_finger;
static uint32_t s_every = FRAME_MS, s_since;
static int s_fx, s_fy;

/* The finger: a light ring with a dark edge */
static void ring(uint8_t *rgb)
{
    for (int y = -15; y <= 15; y++)
        for (int x = -15; x <= 15; x++) {
            int d2 = x * x + y * y, px = s_fx + x, py = s_fy + y;
            if (d2 < 81 || d2 > 225 || px < 0 || py < 0 || px >= LCD_W || py >= LCD_H) continue;
            memset(rgb + 3 * (py * LCD_W + px), d2 >= 110 && d2 <= 185 ? 0xE0 : 0x40, 3);
        }
}

static void grab(uint32_t ms)
{
    static uint8_t f[LCD_H * LCD_W * 3];
    memcpy(f, g_fb, sizeof(f));
    if (s_finger && g_touch_down) ring(f);
    gif_frame(&s_gif, f, ms);
}

static void on_step(void)
{
    comm_tick(&s_fe, mb_ms());
    if (!s_rec || (s_since += 5) < s_every) return;
    s_since = 0;
    grab(FRAME_MS);
}

static void rec_begin(bool finger)
{
    gif_begin(&s_gif, LCD_W, LCD_H);
    s_rec = true;
    s_finger = finger;
    s_every = FRAME_MS;
    s_since = 0;
    grab(FRAME_MS);
}

static void rec_end(const char *name, uint32_t hold_ms)
{
    char p[300];
    grab(hold_ms);
    s_rec = false;
    uint32_t ms = 0;
    for (int i = 0; i < s_gif.n; i++) ms += s_gif.ms[i];
    int n = s_gif.n, c = s_gif.ncol;
    snprintf(p, sizeof(p), "%s/%s.gif", g_out, name);
    long size = gif_save(&s_gif, p);
    printf("%-16s %3u.%u s %4d frames %3d colours %5ld KB\n", name, ms / 1000, ms / 100 % 10, n, c, size / 1024);
}

/* Not good enough: the next seed gets its chance */
static void rec_drop(void)
{
    s_rec = false;
    for (int i = 0; i < s_gif.n; i++) free(s_gif.px[i]);
}

/* Waiting for the radio, shown faster than it is */
static bool wait_fast(bool (*c)(void), uint32_t ms, uint32_t speed)
{
    s_every = FRAME_MS * speed;
    bool ok = wait_for(c, ms);
    s_every = FRAME_MS;
    return ok;
}

/* A tap that can be seen */
static void slow_tap(int x, int y)
{
    s_fx = x;
    s_fy = y;
    press_at(x, y);
    step_ms(280);
    g_touch_down = false;
    step_ms(320);
}

/* ---------------------------------------------------------- SIGNAL RUN */
#define AHEAD 55
/* late: frames until a key works, 1 or 2 */
static long fly_late(const game_t *now, int late, int held, int d1, int n1, int d2, int n2, bool bomb)
{
    static game_t g;
    g = *now;
    int i = 0;
    for (; i < AHEAD && g.st == GS_PLAY; i++) {
        int d = i < late ? held : i < late + n1 ? d1 : i < late + n1 + n2 ? d2 : 0;
        gm_input_t in = {.up = d < 0, .down = d > 0, .bomb = bomb && i == late, .bomb_press = bomb && i == late};
        game_step(&g, &in);
    }
    if (g.st == GS_DYING) return i * 1000L;
    int middle = (game_ceil(&g, 14) + game_floor(&g, 14)) / 2, off = g.ship_y - middle;
    return 1000000 + 4L * (long)(g.score - now->score) - (off < 0 ? -off : off);
}

static long fly(const game_t *now, int held, int d1, int n1, int d2, int n2, bool bomb)
{
    long a = fly_late(now, 1, held, d1, n1, d2, n2, bomb), b = fly_late(now, 2, held, d1, n1, d2, n2, bomb);
    return a < b ? a : b;
}

static void pilot(uint32_t frames, bool (*until)(void))
{
    static const int turn[] = {0, -1, 1}, len[] = {4, 10, 20};
    int held = 0, age = 2;     /* a key is held for two frames or longer */
    for (uint32_t f = 0; f < frames && page_game_state()->st == GS_PLAY && !until(); f++) {
        const game_t *g = page_game_state();
        long best = -1;
        int dir = 0;
        bool drop = false;
        for (int bomb = 0; bomb < 2; bomb++)
            for (int a = 0; a < 3; a++)
                for (int n = 0; n < 3; n++)
                    for (int b = 0; b < 3; b++) {
                        if (age < 2 && turn[a] != held) continue;
                        long v = fly(g, held, turn[a], len[n], turn[b], 10, bomb) - 60 * bomb;
                        if (v > best) { best = v; dir = turn[a]; drop = bomb; }
                    }
        age = dir == held ? age + 1 : 1;
        held = dir;
        g_adk_key = dir < 0 ? 2 : dir > 0 ? 3 : 0;
        g_wire[CFG_BTN_B] = drop ? SW_GND : SW_OPEN;
        step_ms(FRAME_MS);
    }
    g_adk_key = 0;
    g_wire[CFG_BTN_B] = SW_OPEN;
}
static bool never(void) { return false; }
static bool crowded(void)       /* a picture with something of everything */
{
    const game_t *g = page_game_state();
    return game_ceil(g, 40) > 30 && game_ceil(g, 90) > 30 && game_count(g, GO_JAMMER) && game_count(g, GO_ROCKET) &&
           game_count(g, GO_JAMMER) + game_count(g, GO_ROCKET) + 2 * game_count(g, GO_DRONE) > 3 &&
           game_count(g, GO_BOOM) && game_count(g, GO_SHOT) > 1;
}
static bool near_end(void) { return page_game_state()->scroll > page_game_state()->stage_len - 330; }

static void signal_run(void)
{
    game_t *g = page_game_state();
    for (uint32_t seed = 1; g->st != GS_CLEAR; seed++) {
        check(seed < 100, "SIGNAL RUN: a stage for the pictures is found");
        play_tap(G_SIGNAL);
        step_ms(600);
        still("signal_run_title");
        game_init(g, seed);
        key(5);
        pilot(3000, crowded);
        if (g->st == GS_PLAY) {
            still("signal_run");
            pilot(3000, near_end);
        }
        if (g->st == GS_PLAY) {
            rec_begin(false);
            pilot(3000, never);
            if (g->st == GS_CLEAR) break;
            rec_drop();
        }
        back();
    }
    still("signal_run_clear");
    step_ms(1200);
    rec_end("signal_run", 800);
    back();
}

/* -------------------------------------------------------- BRICK BREAKER */
#define LATE 2                 /* frames from pressing or releasing a key to the platform */
#define SHORTEST 4             /* frames; the firmware takes a shorter press for contact bounce */
typedef struct { int8_t k[LATE]; uint8_t age; } keys_t; /* pressed, not seen yet; the oldest first */

/* The key for the next frame, from where the platform will be by then */
static int steer(const br_t *g, keys_t *q, int to)
{
    int at = g->pad_x + g->pad_w / 2;
    for (int i = 0; i < LATE; i++) at += q->k[i] * BR_PAD_SPEED;
    int k = q->k[LATE - 1], want = to - at > 14 ? 1 : to - at < -14 ? -1 : 0;
    if (q->age >= SHORTEST && want != k) {
        k = k ? 0 : want;      /* let go before the other key */
        q->age = 0;
    }
    if (q->age < SHORTEST) q->age++;
    memmove(q->k, q->k + 1, LATE - 1);
    q->k[LATE - 1] = (int8_t)k;
    return k;
}

static long bounce(const br_t *now, keys_t q, int to)
{
    static br_t g;
    g = *now;
    long v = 0;
    for (int i = 0; i < 170 && g.st == BRS_PLAY; i++) {
        br_input_t in = {.dir = q.k[0], .target = -1};
        int balls = br_balls(&g);
        steer(&g, &q, to);
        br_step(&g, &in);
        if (g.events & BRE_BONUS) v += 400;
        if (br_balls(&g) < balls) v -= 250;
    }
    if (g.st == BRS_READY || g.st == BRS_OVER) return -100000 + v;
    int off = now->pad_x + now->pad_w / 2 - to;
    return v + (long)(g.score - now->score) * 4 - (off < 0 ? -off : off) / 16;
}

static int s_got;              /* the bonuses caught: 1 more balls, 2 the wide platform */
static void paddle(uint32_t ms, bool (*until)(void))
{
    br_t *g = bricks_state();
    keys_t q = {{0}, SHORTEST};
    int to = BR_W / 2;
    for (uint32_t t = 0; t < ms && g->st == BRS_PLAY && !until(); t += 20) {
        if (t % 160 == 0) {
            long best = bounce(g, q, to);
            for (int x = 32; x <= BR_W - 32; x += 16) {
                long v = bounce(g, q, x);
                if (v > best + 8) { best = v; to = x; }
            }
        }
        int k = steer(g, &q, to);
        g_adk_key = k < 0 ? 1 : k > 0 ? 4 : 0;
        step_ms(20);
        s_got |= (br_balls(g) > 1) | (g->pad_w == BR_PAD_WIDE) << 1;
    }
    g_adk_key = 0;
}
static bool busy(void)         /* a picture with both bonuses at work and bricks left */
{
    const br_t *g = bricks_state();
    if (g->stage < 2 || g->left < 12 || br_balls(g) < 3 || g->pad_w != BR_PAD_WIDE) return false;
    for (int i = 0; i < BR_BALLS; i++)
        for (int k = 0; k < i; k++)
            if (g->ball[i].on && g->ball[k].on &&
                abs(g->ball[i].x - g->ball[k].x) + abs(g->ball[i].y - g->ball[k].y) < 60 * 256) return false;
    return true;               /* and the balls are apart */
}

/* Goes on after a lost ball, until the stage is cleared or until() */
static void stage(bool (*until)(void))
{
    br_t *g = bricks_state();
    while (!until() && g->st != BRS_CLEAR) {
        if (g->st == BRS_READY) key(5);
        paddle(600000, until);
        check(g->st != BRS_OVER, "the brick breaker is not lost");
    }
}

static void bricks(void)
{
    br_t *g = bricks_state();
    for (uint32_t seed = 1; ; seed++) {
        check(seed < 300, "BRICK BREAKER: a stage for the pictures is found");
        play_tap(G_BRICKS);
        step_ms(200);
        still("bricks_title");
        br_init(g, seed);
        s_got = 0;
        key(5);
        rec_begin(false);
        step_ms(700);
        key(5);
        paddle(17000, never);
        if (g->st == BRS_PLAY && s_got == 3) break;
        rec_drop();
        back();
    }
    rec_end("bricks", 600);
    stage(never);
    step_ms(200);
    still("bricks_clear");
    for (uint32_t seed = 1; !busy(); seed++) {
        check(seed < 300, "BRICK BREAKER: a busy stage is found");
        while (!busy() && g->stage < 4) {
            step_ms(2500);     /* the next stage starts by itself */
            stage(busy);
        }
        if (busy()) break;
        back();
        play_tap(G_BRICKS);
        br_init(g, seed);
        key(5);
    }
    still("bricks");
    back();
}

/* ------------------------------------------------- checkers, the program */
static ck_board_t s_ck;
static int ck_men(int side)
{
    int n = 0;
    for (int s = 0; s < CK_SQ; s++) n += CK_IS(s_ck.sq[s], side);
    return n;
}

static void good_move(const ck_board_t *b, int level, ck_move_t *m)
{
    static ckai_job_t j;
    memset(&j, 0, sizeof(j));
    j.board = *b;
    j.now_ms = mb_ms;
    j.seed = 5;
    ckai_level(&j, level);
    ckai_search(&j);
    check(j.found, "a move is found");
    *m = j.best;
}

/* taps a move; long captures square by square when the end alone is not enough */
static void tap_move(const ck_move_t *m, void (*t)(int, int))
{
    for (int i = 0; i < 2; i++) {
        int sq = i ? ck_end(m) : m->path[0], r = ck_row(sq), c = ck_col(sq);
        if ((g_pair.st == GP_PLAYING ? g_ck.my_colour : g_set.ai_colour) == CK_BLACK) { r = 9 - r; c = 9 - c; }
        t(4 + c * 28 + 14, 35 + r * 28 + 14);
    }
}

/* our move, then the answer of the program */
static void ck_turn(void (*t)(int, int))
{
    ck_move_t m;
    good_move(&s_ck, CKAI_MEDIUM, &m);
    g_worker_arg = NULL;
    tap_move(&m, t);
    ck_apply(&s_ck, &m);
    for (int i = 0; i < 100 && !g_worker_arg; i++) step_ms(20);
    const ckai_job_t *j = g_worker_arg;
    check(j && j->found && !memcmp(&j->board, &s_ck, sizeof(s_ck)), "the program answers the move that was tapped");
    ck_apply(&s_ck, &j->best);
    step_ms(900);
}

static void checkers(void)
{
    g_set.ai_level = CKAI_EASY;
    play_tap(G_CHECKERS);
    step_ms(300);
    ck_board_init(&s_ck, CK_WHITE);
    for (int i = 0; i < 6; i++) ck_turn(tap);
    rec_begin(true);
    step_ms(600);
    for (int i = 0; i < 7; i++) ck_turn(slow_tap);
    rec_end("checkers", 1500);
    still("checkers");
    ck_list_t l;
    ck_moves(&s_ck, &l);
    board_tap(l.m[0].path[0]);
    still("checkers_choose");
    board_tap(l.m[0].path[0]);
    tap(229, 15);
    still("checkers_dark");
    tap(229, 15);
    printf("checkers: white %d, black %d\n", ck_men(CK_WHITE), ck_men(CK_BLACK));
    back();
}

/* ---------------------------------------------------- dots, the program */
static dt_game_t s_dt;
static void slow_dot(int q)
{
    int x = 8 + q % DT_N * 23 + 11, y = 38 + q / DT_N * 23 + 11;
    slow_tap(x, y);
    slow_tap(x, y);
}
static void quick_dot(int q)
{
    dot_tap(q % DT_N, q / DT_N);
    dot_tap(q % DT_N, q / DT_N);
}

/* the program's answer is read from the screen: the one new blue dot */
static void dt_turn(void (*put)(int))
{
    static const uint8_t blue[3] = {0x10, 0x40, 0xD0};
    int m = dt_ai(&s_dt, 2, 11);
    check(m != DT_PASS && dt_legal(&s_dt, m), "a point is found");
    put(m);
    dt_play(&s_dt, m);
    step_ms(1300);
    for (int q = 0; q < DT_PTS; q++)
        if (dt_legal(&s_dt, q) && !memcmp(g_fb[38 + q / DT_N * 23 + 11][8 + q % DT_N * 23 + 11], blue, 3)) {
            dt_play(&s_dt, q);
            return;
        }
    check(0, "the program's dot is on the screen");
}

static void dots(void)
{
    g_set.ai_level = 0;
    play_tap(G_DOTS);
    step_ms(300);
    dt_init(&s_dt, DT_SIDE_RED);
    dt_turn(quick_dot);
    rec_begin(true);
    step_ms(600);
    for (int i = 0; i < 8; i++) dt_turn(slow_dot);
    rec_end("dots", 1500);
    for (int i = 0; i < 40 && s_dt.score[0] < 5; i++) dt_turn(quick_dot);
    still("dots");
    tap(229, 15);
    still("dots_dark");
    tap(229, 15);
    printf("dots: red %d, blue %d after %d moves\n", s_dt.score[0], s_dt.score[1], s_dt.ply);
    back();
}

/* ------------------------------------------------------------- the chat */
static void friend_says(uint32_t to, const char *t)
{
    comm_chat(&s_fc, to, t, mb_ms());
    check(wait_for(sent, 90000), "the friend's message is sent");
    step_ms(1500);
}
static void we_say(uint32_t to, const char *t)
{
    comm_chat(&g_comm, to, t, mb_ms());
    check(wait_for(sent, 90000), "our message is sent");
    step_ms(1500);
}
static bool read_by_friend(void) { return chat_get(&g_comm.chat, g_comm.chat.last)->status == CS_READ; }

static void slow_type(const char *const rows[3], const char *t)
{
    while (*t) {
        int len = (*t & 0x80) ? 2 : 1;
        for (int r = 0; r < 3 && *t != ' '; r++) {
            int n = 0, at = -1;
            for (const char *p = rows[r]; *p; p += (*p & 0x80) ? 2 : 1, n++)
                if (!strncmp(p, t, (size_t)len)) at = n;
            if (at < 0) continue;
            int kw = 480 / n > 48 ? 48 : 480 / n;
            s_fx = (480 - kw * n) / 2 + at * kw + kw / 2;
            s_fy = 136 + r * 44 + 22;
        }
        if (*t == ' ') { s_fx = 240; s_fy = 290; }
        press_at(s_fx, s_fy);
        step_ms(120);
        g_touch_down = false;
        step_ms(80);
        t += len;
    }
}

static void chat(void)
{
    tab(1);
    friend_says(MTC_BROADCAST, T("Hi everyone! Who is here?", "Привіт усім! Хто тут?"));
    comm_chat(&s_fe, MTC_BROADCAST, T("Me! We are on the second floor.", "Я! Ми на другому поверсі."), mb_ms());
    step_ms(15000);
    we_say(MTC_BROADCAST, T("Hi! I'm here too.", "Привіт! Я теж тут."));
    friend_says(ME, T("How are you? We are in the shelter, no mobile signal, but the radio works.",
                      "Як справи? Ми в сховищі, зв'язку немає, але радіо працює."));
    we_say(FRIEND, T("I'm fine! Shall we play checkers?", "Усе добре! Зіграємо в шашки?"));
    friend_says(ME, T("Yes! I'll invite you.", "Так! Зараз запрошу."));
    step_ms(500);
    still("chat");
    tap(428, 300);
    step_ms(300);
    still("people");
    back();

    /* an answer typed on the keyboard, delivered, and the reply */
    chat_set_recipient(FRIEND);
    tab(0);
    tab(1);
    step_ms(300);
    rec_begin(true);
    step_ms(900);
    slow_tap(286, 300);
#ifndef MB_LANG_UK
    slow_tap(88, 290);
#endif
    slow_tap(28, 290);
    slow_type(T(k_lat, k_ua), T("great, send it now", "надсилай запрошення"));
    step_ms(300);
    still("keyboard");
    slow_tap(444, 290);
    check(ui_current() == &page_chat, "the message is on its way");
    check(wait_fast(read_by_friend, 90000, 8), "the friend's Meshboy confirms it");
    step_ms(1200);
    uint32_t last = g_comm.chat.last;
    comm_chat(&s_fc, ME, T("Look in GAMES!", "Дивись в ІГРИ!"), mb_ms());
    s_every = FRAME_MS * 8;
    for (int i = 0; i < 1000 && g_comm.chat.last == last; i++) step_ms(50);
    s_every = FRAME_MS;
    rec_end("chat", 2500);
}

/* ------------------------------------------------- games with the friend */
static bool invited(void) { return gp_invites(&g_pair) > 0; }
static bool friend_to_move(void)
{
    return s_fg.st == GP_PLAYING && !s_fg.move_open && s_fk.g.b.side == s_fk.my_colour;
}

static void friend_checkers(void)
{
    ck_move_t m;
    check(wait_fast(friend_to_move, 120000, 10), "our move arrives");
    good_move(&s_fk.g.b, CKAI_EASY, &m);
    ckpair_play(&s_fk, &s_fg, &m, mb_ms());
    check(wait_fast(my_turn, 120000, 10), "the friend's move arrives");
    step_ms(900);
}

static void our_checkers(void)
{
    ck_move_t m;
    good_move(&g_ck.g.b, CKAI_MEDIUM, &m);
    tap_move(&m, slow_tap);
}

static void together(void)
{
    tab(2);
    step_ms(300);
    rec_begin(true);
    step_ms(500);
    gp_invite(&s_fg, ME, MBG_CHECKERS100, mb_ms());
    check(wait_fast(invited, 60000, 10), "the invitation arrives");
    step_ms(900);
    still("invitation");
    slow_tap(324, 244);
    check(wait_fast(seated, 60000, 10) && g_pair.st == GP_CHOOSING, "the seat is confirmed");
    step_ms(700);
    still("choose_colour");
    slow_tap(385, 320 - 6 - 120 + 18);
    check(g_pair.st == GP_PLAYING && g_ck.my_colour == CK_WHITE, "white is chosen");
    check(wait_fast(playing, 60000, 10), "the friend's board starts");
    step_ms(400);
    for (int i = 0; i < 3; i++) {
        our_checkers();
        friend_checkers();
    }
    comm_chat(&s_fc, ME, T("Good move!", "Гарний хід!"), mb_ms());
    s_every = FRAME_MS * 8;
    for (int i = 0; i < 1000 && !toast_active(); i++) step_ms(50);
    s_every = FRAME_MS;
    check(toast_active(), "a message comes in during the game");
    step_ms(400);
    still("notice");
    step_ms(1800);
    our_checkers();
    rec_end("friend", 1500);
    for (int i = 0; i < 14 && g_pair.st == GP_PLAYING; i++) {
        friend_checkers();
        our_checkers();
    }
    friend_checkers();
    still("checkers_friend");
    tap(385, 320 - 6 - 40 + 18);
    tap(385, 320 - 6 - 80 + 18);
    step_ms(60000);
    tap(385, 320 - 6 - 40 + 18);
    check(ui_current() == &page_games && g_pair.st == GP_IDLE, "the game of checkers is closed");

    /* Dots: both sides play well, until red has captured something */
    gp_invite(&s_fg, ME, MBG_DOTS, mb_ms());
    check(wait_for(invited, 60000), "the invitation to Dots arrives");
    step_ms(300);
    tap(324, 244);
    check(wait_for(seated, 60000) && g_pair.st == GP_CHOOSING, "the seat is confirmed");
    tap(385, 320 - 6 - 120 + 18);
    check(wait_for(playing, 60000), "the friend's board starts");
    for (int i = 0; i < 45 && (g_dt.g.score[0] < 3 || !g_dt.g.score[1]); i++) {
        quick_dot(dt_ai(&g_dt.g, 1, 3));
        check(wait_for(dt_friend_turn, 120000), "our dot arrives");
        dtpair_play(&s_fd, &s_fg, dt_ai(&s_fd.g, 1, 4), mb_ms());
        check(wait_for(dt_my_turn, 120000), "the friend's dot arrives");
    }
    step_ms(300);
    still("dots_friend");
    printf("dots with the friend: red %d, blue %d\n", g_dt.g.score[0], g_dt.g.score[1]);
    tap(385, 320 - 6 - 40 + 18);
    tap(385, 320 - 6 - 80 + 18);
    step_ms(60000);
    tap(385, 320 - 6 - 40 + 18);
}

/* ------------------------------------------------- settings, first start */
static void touch_calibration(void)
{
    static const int pts[5][2] = {{40, 40}, {440, 40}, {40, 280}, {440, 280}, {240, 160}};
    tile(2);
    tap(239, 65);
    for (int i = 0; i < 5; i++) {
        press_at(pts[i][0], pts[i][1]);
        step_ms(500);
        g_touch_down = false;
        step_ms(80);
    }
    tap(375, 235);
    tap(140, 245);
    check(tin_cal_state() == TIN_CAL_SAVED, "touch calibration is saved");
    for (int i = 0; i < 3 && ui_current() != &page_menu; i++) back();
}

static void settings(void)
{
    tile(9);
    step_ms(300);
    tap(240, 34 + 12);
#ifndef MB_LANG_UK
    tap(88, 290);
#endif
    tap(28, 290);
    type(T(k_lat, k_ua), T("olenka", "оленка"));
    kbd_ok();
    comm_set_clock(&g_comm, 1798387500u, CLK_MANUAL, mb_ms()); /* 18:05 */
    tap(226, 300);
    step_ms(2500);
    check(wait_for(applied, 60000) && g_comm.mt.apply == MTC_AP_OK, "the radio has the settings");
    step_ms(500);
    still("communicator");
    back();
    tile(10);
    step_ms(400);
    still("link");
    back();
    tile(11);
    still("wiring");
    back();
    tile(5);
    btn(CFG_BTN_A);
    btn(CFG_BTN_A);
    btn(CFG_BTN_B);
    g_wire[CFG_BTN_MODE] = SW_GND;
    step_ms(100);
    still("buttons");
    g_wire[CFG_BTN_MODE] = SW_OPEN;
    step_ms(100);
    back();
    step_ms(300);
    still("config");
}

/* Switching on, then the three modes with the button MODE */
static void tour(void)
{
    splash_draw();
    splash_countdown(2300);
    still("splash");
    rec_begin(false);
    for (int left = 2300; left > 0; left -= FRAME_MS) { /* the main loop does not run yet */
        splash_countdown((uint32_t)left);
        grab(FRAME_MS);
    }
    mode_open(MODE_CONFIG);
    step_ms(1800);
    mode_press();
    step_ms(2200);
    mode_press();
    step_ms(1800);
    rec_end("modes", 400);
}

int main(int argc, char **argv)
{
    check(argc == 2, "usage: docs_screens <folder>");
    g_out = argv[1];
    sim_begin(T("Taras", "Тарас"));
    third_begin();
    s_ra.serial_on = true;     /* `make radio-setup` was done */
    s_on_step = on_step;
    mode_open(MODE_CONFIG);
    saver_init(time_us_64());
    check(wait_for(ready, 20000), "the radio answers");
    touch_calibration();
    calibrate_adkey();
    check(adk_rt_ready(), "the AD KEY is calibrated");
    settings();
    chat();
    tour();
    tab(2);
    step_ms(300);
    still("games");
    tap(409, 244);             /* KEY SETUP is above the invitations */
    if (ui_current() != &page_keys) {
        key(2); key(3); key(3); key(3); key(4);
        key(5);
    }
    check(ui_current() == &page_keys, "KEY SETUP opens");
    still("keys");
    back();
    signal_run();
    bricks();
    checkers();
    dots();
    together();
    return sim_audit_report() ? 1 : 0;
}
