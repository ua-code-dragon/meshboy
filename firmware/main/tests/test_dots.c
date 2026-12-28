/* Dots: rules, the program, the position for the radio, whole paired games */
#include <time.h>
#include "core/dots.h"
#include "unit.h"

#define P(x, y) ((y) * DT_N + (x))

static uint32_t s_rng = 4242;
static uint32_t rnd(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }

static void blank(dt_game_t *g)
{
    dt_init(g, DT_SIDE_RED);
    memset(g->p, DT_EMPTY, sizeof(g->p));
    g->free = DT_PTS;
}

/* one dot of this colour, whoever's turn it was */
static void put(dt_game_t *g, int x, int y, int colour)
{
    g->side = (uint8_t)colour;
    CHECK(dt_legal(g, P(x, y)));
    dt_play(g, P(x, y));
}

/* counters and states agree, and the position survives the radio */
static void consistent(const dt_game_t *g)
{
    int free = 0, taken[2] = {0, 0};
    for (int i = 0; i < DT_PTS; i++) {
        free += g->p[i] == DT_EMPTY;
        taken[0] += g->p[i] == DT_RED_TAKEN;
        taken[1] += g->p[i] == DT_BLUE_TAKEN;
        CHECK(g->p[i] <= DT_BLUE_TAKEN);
    }
    CHECK_EQ_INT(g->free, free);
    CHECK_EQ_INT(g->score[DT_SIDE_RED], taken[1]);
    CHECK_EQ_INT(g->score[DT_SIDE_BLUE], taken[0]);
    uint8_t b[DT_PACK];
    dt_game_t u;
    dt_pack(g, b);
    CHECK(dt_unpack(b, &u));
    CHECK(!memcmp(u.p, g->p, DT_PTS) && u.side == g->side && u.passes == g->passes && u.last == g->last);
    CHECK(u.free == g->free && u.score[0] == g->score[0] && u.score[1] == g->score[1] && u.result == g->result);
    CHECK(dt_hash(&u) == dt_hash(g));
}

static void start(void)
{
    dt_game_t g;
    dt_init(&g, DT_SIDE_BLUE);
    CHECK(g.side == DT_SIDE_BLUE && g.free == DT_PTS - 4 && g.last == DT_NONE && g.result == DT_ONGOING);
    CHECK(g.p[P(5, 5)] == DT_RED && g.p[P(6, 6)] == DT_RED && g.p[P(6, 5)] == DT_BLUE && g.p[P(5, 6)] == DT_BLUE);
    CHECK(!dt_legal(&g, P(5, 5)) && dt_legal(&g, P(0, 0)) && dt_legal(&g, DT_PASS));
    CHECK(!dt_legal(&g, -1) && !dt_legal(&g, DT_PTS) && !dt_legal(&g, DT_NONE));
    consistent(&g);
}

static void captures(void)
{
    dt_game_t g;
    /* a diamond of four takes one dot; the fourth dot closes it */
    blank(&g);
    put(&g, 3, 3, DT_SIDE_BLUE);
    put(&g, 3, 2, DT_SIDE_RED);
    put(&g, 2, 3, DT_SIDE_RED);
    put(&g, 4, 3, DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 0 && g.p[P(3, 3)] == DT_BLUE);
    put(&g, 3, 4, DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 1 && g.p[P(3, 3)] == DT_BLUE_TAKEN && dt_owner(g.p[P(3, 3)]) == DT_SIDE_RED);
    consistent(&g);

    /* an area with an empty point: the point leaves the game */
    blank(&g);
    put(&g, 3, 3, DT_SIDE_BLUE);
    static const int ring[6][2] = {{3, 2}, {4, 2}, {5, 3}, {4, 4}, {3, 4}, {2, 3}};
    for (int i = 0; i < 6; i++) put(&g, ring[i][0], ring[i][1], DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 1 && g.p[P(4, 3)] == DT_AREA_RED && !dt_legal(&g, P(4, 3)));
    CHECK(g.free == DT_PTS - 8);
    consistent(&g);

    /* the edge is not a wall */
    blank(&g);
    put(&g, 0, 5, DT_SIDE_BLUE);
    put(&g, 0, 4, DT_SIDE_RED);
    put(&g, 1, 5, DT_SIDE_RED);
    put(&g, 0, 6, DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 0 && g.p[P(0, 5)] == DT_BLUE);

    /* one dot closes two areas at once */
    blank(&g);
    put(&g, 3, 3, DT_SIDE_BLUE);
    put(&g, 5, 3, DT_SIDE_BLUE);
    static const int two[6][2] = {{3, 2}, {2, 3}, {3, 4}, {5, 2}, {6, 3}, {5, 4}};
    for (int i = 0; i < 6; i++) put(&g, two[i][0], two[i][1], DT_SIDE_RED);
    put(&g, 4, 3, DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 2);
    consistent(&g);

    /* captured dots are not scored again and make no chain: blue takes the red
     * diamond around its own captured dot, red keeps its point */
    blank(&g);
    put(&g, 5, 5, DT_SIDE_BLUE);
    static const int dia[4][2] = {{5, 4}, {4, 5}, {6, 5}, {5, 6}};
    for (int i = 0; i < 4; i++) put(&g, dia[i][0], dia[i][1], DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 1);
    static const int big[8][2] = {{5, 3}, {4, 4}, {6, 4}, {3, 5}, {7, 5}, {4, 6}, {6, 6}, {5, 7}};
    for (int i = 0; i < 8; i++) put(&g, big[i][0], big[i][1], DT_SIDE_BLUE);
    CHECK(g.score[DT_SIDE_BLUE] == 4 && g.score[DT_SIDE_RED] == 1);
    CHECK(g.p[P(5, 5)] == DT_BLUE_TAKEN && g.p[P(5, 4)] == DT_RED_TAKEN);
    consistent(&g);
}

static void closed_areas(void)
{
    dt_game_t g;
    /* closed with nothing inside: no capture; a dot put in is lost */
    blank(&g);
    static const int dia[4][2] = {{8, 7}, {7, 8}, {9, 8}, {8, 9}};
    for (int i = 0; i < 4; i++) put(&g, dia[i][0], dia[i][1], DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 0 && dt_legal(&g, P(8, 8)));
    put(&g, 8, 8, DT_SIDE_BLUE);
    CHECK(g.score[DT_SIDE_RED] == 1 && g.p[P(8, 8)] == DT_BLUE_TAKEN);
    consistent(&g);

    /* ... unless that dot captures: blue closes a diamond around a dot of the
     * red ring from inside and stays */
    blank(&g);
    for (int y = 0; y < DT_N; y++)
        for (int x = 0; x < DT_N; x++)
            if (abs(x - 6) + abs(y - 6) == 3) put(&g, x, y, DT_SIDE_RED);
    CHECK(g.score[DT_SIDE_RED] == 0);
    put(&g, 6, 2, DT_SIDE_BLUE);
    put(&g, 5, 3, DT_SIDE_BLUE);
    put(&g, 7, 3, DT_SIDE_BLUE);
    put(&g, 6, 4, DT_SIDE_BLUE); /* inside the ring */
    CHECK(g.score[DT_SIDE_BLUE] == 1 && g.score[DT_SIDE_RED] == 0);
    CHECK(g.p[P(6, 3)] == DT_RED_TAKEN && g.p[P(6, 4)] == DT_BLUE);
    /* the ring has a hole now: another blue dot inside is safe */
    put(&g, 6, 6, DT_SIDE_BLUE);
    CHECK(g.p[P(6, 6)] == DT_BLUE && g.score[DT_SIDE_RED] == 0);
    consistent(&g);
}

static void ending(void)
{
    dt_game_t g;
    dt_init(&g, DT_SIDE_RED);
    dt_play(&g, DT_PASS);
    CHECK(g.passes == 1 && g.side == DT_SIDE_BLUE && g.last == DT_PASS && g.result == DT_ONGOING);
    dt_play(&g, P(0, 0));
    CHECK(g.passes == 0);
    dt_play(&g, DT_PASS);
    consistent(&g);
    dt_play(&g, DT_PASS);
    CHECK(g.result == DT_DRAW && !dt_legal(&g, P(1, 1)) && !dt_legal(&g, DT_PASS));
    consistent(&g);

    /* the board fills up; random play gives every kind of capture */
    int results[4] = {0}, longest = 0, caps = 0;
    for (int n = 0; n < 2000; n++) {
        dt_init(&g, (int)(n & 1));
        while (g.result == DT_ONGOING && g.ply < 400) {
            int m = DT_PASS;
            if (rnd() % 64) {
                int k = (int)(rnd() % g.free);
                for (int i = 0; i < DT_PTS; i++)
                    if (g.p[i] == DT_EMPTY && k-- == 0) m = i;
            }
            CHECK(dt_legal(&g, m));
            dt_play(&g, m);
            if (n < 200) consistent(&g);
        }
        CHECK(g.result != DT_ONGOING);
        results[g.result]++;
        caps += g.score[0] + g.score[1];
        if (g.ply > longest) longest = g.ply;
    }
    CHECK(results[DT_RED_WINS] > 100 && results[DT_BLUE_WINS] > 100);
    printf("  2000 random games: red %d, blue %d, draws %d; %d moves at most, %.1f captured per game\n",
           results[DT_RED_WINS], results[DT_BLUE_WINS], results[DT_DRAW], longest, caps / 2000.0);
}

static void radio_position(void)
{
    dt_game_t g;
    uint8_t b[DT_PACK];
    dt_init(&g, DT_SIDE_RED);
    dt_pack(&g, b);
    b[0] |= 7; /* point 0: no such state */
    CHECK(!dt_unpack(b, &g));
    dt_pack(&g, b);
    b[54] = 3 << 1;
    CHECK(!dt_unpack(b, &g));
    dt_pack(&g, b);
    b[55] = 200;
    CHECK(!dt_unpack(b, &g));
    dt_pack(&g, b);
    CHECK(DT_PACK <= GP_DATA_MAX && dt_unpack(b, &g));
    for (int i = 0; i < 2000; i++) { /* rubbish is refused or gives a sound position */
        for (int k = 0; k < DT_PACK; k++) b[k] = (uint8_t)rnd();
        if (dt_unpack(b, &g)) consistent(&g);
    }
}

/* ---------------------------------------------------------------- program */
static int ai_moves;
static double ai_max_ms;
static int ai(const dt_game_t *g, int level)
{
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    int m = dt_ai(g, level, rnd());
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    if (ms > ai_max_ms) ai_max_ms = ms;
    ai_moves++;
    CHECK(dt_legal(g, m));
    return m;
}

static void program(void)
{
    dt_game_t g;
    /* takes what it can take, on every level */
    for (int level = 0; level < 3; level++) {
        blank(&g);
        put(&g, 5, 5, DT_SIDE_BLUE);
        put(&g, 5, 4, DT_SIDE_RED);
        put(&g, 4, 5, DT_SIDE_RED);
        put(&g, 6, 5, DT_SIDE_RED);
        g.side = DT_SIDE_RED;
        CHECK_EQ_INT(ai(&g, level), P(5, 6));
    }
    /* hard always saves its dot, medium mostly */
    int saved = 0;
    g.side = DT_SIDE_BLUE;
    for (int n = 0; n < 40; n++) {
        CHECK_EQ_INT(ai(&g, 2), P(5, 6));
        saved += ai(&g, 1) == P(5, 6);
    }
    printf("  medium saved its dot %d times in 40\n", saved);
    CHECK(saved >= 20 && saved < 40);
    /* never into an area the other side has closed */
    for (int level = 0; level < 3; level++)
        for (int n = 0; n < 20; n++) {
            blank(&g);
            static const int dia[4][2] = {{8, 7}, {7, 8}, {9, 8}, {8, 9}};
            for (int i = 0; i < 4; i++) put(&g, dia[i][0], dia[i][1], DT_SIDE_RED);
            put(&g, 2, 2, DT_SIDE_BLUE);
            g.side = DT_SIDE_BLUE;
            CHECK(ai(&g, level) != P(8, 8));
        }
    /* answers a pass with a pass when not behind; plays on when it can capture */
    dt_init(&g, DT_SIDE_RED);
    dt_play(&g, DT_PASS);
    CHECK(ai(&g, 1) == DT_PASS);
    blank(&g);
    put(&g, 5, 5, DT_SIDE_RED);
    put(&g, 5, 4, DT_SIDE_BLUE);
    put(&g, 4, 5, DT_SIDE_BLUE);
    put(&g, 6, 5, DT_SIDE_BLUE);
    put(&g, 0, 0, DT_SIDE_BLUE); /* fills a turn */
    g.side = DT_SIDE_RED;
    g.score[DT_SIDE_RED] = 1; /* red ahead, as if captured before */
    dt_play(&g, DT_PASS);
    CHECK_EQ_INT(ai(&g, 1), P(5, 6));
}

/* whole games: returns the winner, -1 for a draw */
static int match(int red_level, int blue_level)
{
    dt_game_t g;
    dt_init(&g, (int)(rnd() & 1));
    while (g.result == DT_ONGOING) {
        int lv = g.side == DT_SIDE_RED ? red_level : blue_level, m;
        if (lv < 0) { /* random, passes now and then late in the game */
            m = DT_PASS;
            if (g.free && (g.ply < 60 || rnd() % 20)) {
                int k = (int)(rnd() % g.free);
                for (int i = 0; i < DT_PTS; i++)
                    if (g.p[i] == DT_EMPTY && k-- == 0) m = i;
            }
            if (!g.free) m = DT_PASS;
        } else {
            m = ai(&g, lv);
        }
        dt_play(&g, m);
    }
    consistent(&g);
    return g.result == DT_RED_WINS ? DT_SIDE_RED : g.result == DT_BLUE_WINS ? DT_SIDE_BLUE : -1;
}

static void strength(void)
{
    static const struct { int a, b, games, min_pct; } k[] = {
        {0, -1, 40, 80}, {1, -1, 40, 95}, {1, 0, 40, 75}, {2, 1, 40, 80},
    };
    for (unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        int won = 0, lost = 0;
        for (int n = 0; n < k[i].games; n++) {
            int red = n & 1, w = red ? match(k[i].a, k[i].b) : match(k[i].b, k[i].a);
            won += w == (red ? DT_SIDE_RED : DT_SIDE_BLUE);
            lost += w == (red ? DT_SIDE_BLUE : DT_SIDE_RED);
        }
        printf("  level %d against %s: %d won, %d lost, %d drawn\n", k[i].a,
               k[i].b < 0 ? "random moves" : k[i].b == 0 ? "level 0" : "level 1", won, lost, k[i].games - won - lost);
        CHECK(won * 100 >= k[i].min_pct * k[i].games);
    }
    printf("  program: %d moves, the slowest %.2f ms on this computer\n", ai_moves, ai_max_ms);
}

/* ------------------------------------------------------------ over the radio */
static bool ready2(void) { return mtc_ready(&unit(0)->c.mt) && mtc_ready(&unit(1)->c.mt); }
static bool invited1(void) { return gp_invites(&unit(1)->gp) > 0; }
static bool choosing1(void) { return unit(1)->gp.st == GP_CHOOSING; }
static bool playing(void) { return unit(0)->gp.st == GP_PLAYING && unit(1)->gp.st == GP_PLAYING; }

static bool my_turn(int i)
{
    unit_t *u = unit(i);
    return u->gp.st == GP_PLAYING && !u->gp.move_open && u->dt.g.result == DT_ONGOING &&
           u->dt.g.side == u->dt.my_colour;
}

static void paired_game(int loss, int dup, uint32_t seed, bool restarts)
{
    unit_reset(2, loss, dup, seed);
    run_until(ready2, 5000);
    unit_t *a = unit(0), *b = unit(1);
    CHECK(a->c.games == 3); /* checkers and dots in HELLO */
    CHECK(gp_invite(&a->gp, NODE[1], MBG_DOTS, g_now));
    CHECK(run_until(invited1, 200000) && b->gp.inv[0].game == MBG_DOTS);
    CHECK(gp_accept(&b->gp, 0, g_now));
    CHECK(run_until(choosing1, 200000) && b->gp.r->game == MBG_DOTS);
    CHECK(gp_start(&b->gp, (uint8_t)(seed & 1), g_now));
    CHECK(run_until(playing, 200000));
    CHECK(b->dt.started && a->dt.started && a->dt.my_colour != b->dt.my_colour);
    CHECK(b->dt.g.side == b->dt.my_colour); /* the guest goes first */
    uint32_t t0 = g_now;
    int moves = 0, restarted = 0;
    while ((a->gp.st != GP_OVER || b->gp.st != GP_OVER) && g_now - t0 < 60000000u) {
        for (int i = 0; i < 2; i++)
            if (my_turn(i)) {
                unit_t *u = unit(i);
                int m = dt_ai(&u->dt.g, i, rnd());
                if (u->dt.g.ply > 50 && rnd() % 25 == 0) m = DT_PASS;
                CHECK(dtpair_play(&u->dt, &u->gp, m, g_now));
                moves++;
            }
        if (restarts && moves >= 15 * (restarted + 1) && restarted < 4) unit_restart(restarted++ & 1);
        for (int i = 0; i < 2; i++)
            if (restarts && unit(i)->gp.st == GP_PLAYING && rnd() % 600 == 0) gp_sync(&unit(i)->gp);
        run_ms(200);
    }
    CHECK(a->gp.st == GP_OVER && b->gp.st == GP_OVER);
    CHECK(a->gp.reason == MBR_FINISHED && b->gp.reason == MBR_FINISHED);
    CHECK(a->dt.g.result != DT_ONGOING && a->dt.g.result == b->dt.g.result);
    CHECK(!memcmp(a->dt.g.p, b->dt.g.p, DT_PTS) && dt_hash(&a->dt.g) == dt_hash(&b->dt.g));
    printf("  loss %d%%, repeats %d%%%s: %d moves, %s %d:%d, %u packets, %.1f h on LoRa timing\n", loss, dup,
           restarts ? ", restarts" : "", moves, dt_result_name(a->dt.g.result), a->dt.g.score[0],
           a->dt.g.score[1], g_air.sent, (g_now - t0) / 3600000.0);
}

static void paired(void)
{
    paired_game(0, 0, 60, false);
    paired_game(15, 20, 61, false);
    paired_game(25, 30, 62, false);
    paired_game(0, 0, 63, true);
    paired_game(10, 20, 64, true);
}

/* moves that are not legal here are refused and change nothing */
static void paired_tampering(void)
{
    unit_reset(2, 0, 0, 65);
    run_until(ready2, 5000);
    unit_t *a = unit(0), *b = unit(1);
    gp_invite(&a->gp, NODE[1], MBG_DOTS, g_now);
    run_until(invited1, 200000);
    gp_accept(&b->gp, 0, g_now);
    run_until(choosing1, 200000);
    gp_start(&b->gp, DT_SIDE_RED, g_now);
    run_until(playing, 200000);
    CHECK(!dtpair_play(&a->dt, &a->gp, P(0, 0), g_now)); /* not a's turn */
    CHECK(!dtpair_play(&b->dt, &b->gp, P(5, 5), g_now)); /* taken point */
    dt_game_t before = a->dt.g;
    /* two refusals; a fourth in a row would close the game (gpair.c) */
    static const uint8_t k_bad[] = {P(5, 5), 200};
    for (unsigned i = 0; i < sizeof(k_bad); i++) {
        uint8_t m[4 + 5] = {0};
        wr16(m, a->gp.session);
        wr16(m + 2, 1);
        m[4] = k_bad[i];
        comm_send(&b->c, NODE[0], MBP_GAME_MOVE, m, sizeof(m), g_now);
        run_ms(40000);
    }
    CHECK(!memcmp(&before, &a->dt.g, sizeof(before)) && a->gp.st == GP_PLAYING);
    /* the boards differ: the next real move repairs them */
    b->dt.g.p[P(0, 0)] = DT_BLUE;
    CHECK(dtpair_play(&b->dt, &b->gp, P(1, 1), g_now));
    run_ms(120000);
    CHECK(!memcmp(a->dt.g.p, b->dt.g.p, DT_PTS) && playing());
}

void suite_dots(void);
void suite_dots(void)
{
    RUN(start);
    RUN(captures);
    RUN(closed_areas);
    RUN(ending);
    RUN(radio_position);
    RUN(program);
    RUN(strength);
    RUN(paired);
    RUN(paired_tampering);
}
