/* 100-cell checkers: rules and program */
#include <time.h>
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/checkers.h"
#include "core/ckai.h"

static long perft(const ck_board_t *b, int d)
{
    ck_list_t l;
    ck_moves(b, &l);
    if (d == 1) return l.n;
    long n = 0;
    for (int i = 0; i < l.n; i++) {
        ck_board_t c = *b;
        ck_apply(&c, &l.m[i]);
        n += perft(&c, d - 1);
    }
    return n;
}

/* Published move counts for international draughts from the starting position */
static void perft_start(void)
{
    static const long want[] = {9, 81, 658, 4265, 27117, 167140, 1049442};
    ck_board_t b;
    ck_board_init(&b, CK_WHITE);
    for (int d = 1; d <= 7; d++) CHECK_EQ_INT(perft(&b, d), want[d - 1]);
    ck_board_init(&b, CK_BLACK); /* symmetric: either side may begin */
    for (int d = 1; d <= 5; d++) CHECK_EQ_INT(perft(&b, d), want[d - 1]);
}

/* squares 1..50 as in the rules; kings have a K */
static void setup(ck_board_t *b, int side, const char *w, const char *k)
{
    memset(b, 0, sizeof(*b));
    b->side = (uint8_t)side;
    for (int c = 0; c < 2; c++) {
        const char *s = c ? k : w;
        while (*s) {
            bool king = *s == 'K';
            if (king) s++;
            int n = (int)strtol(s, (char **)&s, 10);
            b->sq[n - 1] = (uint8_t)((c ? CK_BM : CK_WM) + (king ? 2 : 0));
            while (*s == ' ') s++;
        }
    }
}

static void perft_middle(void)
{
    /* "Woldouby" position and a king ending, values from published perft tables */
    static const long want[] = {6, 12, 30, 73, 215, 590, 1944, 6269};
    ck_board_t b;
    setup(&b, CK_WHITE, "25 27 28 30 32 33 34 35 37 38", "12 13 14 16 18 19 21 23 24 26");
    for (int d = 1; d <= 8; d++) CHECK_EQ_INT(perft(&b, d), want[d - 1]);
}

static void capture_rules(void)
{
    ck_board_t b;
    ck_list_t l;
    /* capturing is compulsory */
    setup(&b, CK_WHITE, "28 40", "23");
    ck_moves(&b, &l);
    CHECK(l.n == 1 && l.m[0].path[0] == 28 - 1 && ck_end(&l.m[0]) == 19 - 1);
    /* men capture backwards too */
    setup(&b, CK_WHITE, "18", "22");
    ck_moves(&b, &l);
    CHECK(l.n == 1 && ck_popcount(l.m[0].cap) == 1 && ck_end(&l.m[0]) == 27 - 1);
    /* the longest capture is compulsory: one piece or two */
    setup(&b, CK_WHITE, "32", "27 28 18");
    ck_moves(&b, &l);
    CHECK(l.n == 1 && ck_popcount(l.m[0].cap) == 2);
    /* a man that only passes the last row is not crowned */
    setup(&b, CK_WHITE, "15", "10 9");
    ck_moves(&b, &l);
    CHECK(l.n == 1 && ck_popcount(l.m[0].cap) == 2 && l.m[0].path[1] == 3 && ck_end(&l.m[0]) == 12);
    ck_apply(&b, &l.m[0]);
    CHECK(b.sq[12] == CK_WM);
    /* a man that ends there is */
    setup(&b, CK_WHITE, "7", "50");
    ck_moves(&b, &l);
    CHECK(l.n == 2);
    ck_apply(&b, &l.m[0]);
    CHECK(b.sq[ck_end(&l.m[0])] == CK_WK && b.side == CK_BLACK);
    /* a king flies, and chooses where to land behind the piece */
    setup(&b, CK_WHITE, "K46", "28");
    ck_moves(&b, &l);
    CHECK(l.n == 5);
    /* captured pieces stay until the end and block: the Turkish stroke */
    setup(&b, CK_WHITE, "K37", "28 19 13 10");
    ck_moves(&b, &l);
    CHECK(l.n >= 1);
    for (int i = 0; i < l.n; i++) CHECK(ck_popcount(l.m[i].cap) == ck_popcount(l.m[0].cap));
    /* no moves: lost */
    ck_game_t g;
    ck_game_init(&g, CK_WHITE);
    setup(&g.b, CK_WHITE, "28", "23 1");
    ck_moves(&g.b, &l);
    ck_game_play(&g, &l.m[0]);
    CHECK(g.result == CK_ONGOING);
    setup(&g.b, CK_WHITE, "28", "23");
    ck_moves(&g.b, &l);
    ck_game_play(&g, &l.m[0]);
    CHECK(g.result == CK_WHITE_WINS);
}

static void play_to(ck_game_t *g, int from, int to)
{
    ck_list_t l;
    ck_moves(&g->b, &l);
    for (int i = 0; i < l.n; i++)
        if (l.m[i].path[0] == from - 1 && ck_end(&l.m[i]) == to - 1) {
            ck_game_play(g, &l.m[i]);
            return;
        }
    CHECK(!"move not legal");
}

static void draws(void)
{
    ck_game_t g;
    ck_game_init(&g, CK_WHITE);
    setup(&g.b, CK_WHITE, "K46 K47", "K5 K4 K3");
    g.nhist = 0;
    g.hist[g.nhist++] = ck_hash(&g.b);
    for (int i = 0; i < 2; i++) { /* the same position for the third time */
        CHECK(g.result == CK_ONGOING);
        play_to(&g, 47, 42); play_to(&g, 4, 9);
        play_to(&g, 42, 47); play_to(&g, 9, 4);
    }
    CHECK(g.result == CK_DRAW_REPEAT);
    /* one king against one: 5 moves each. The first move enters the ending. */
    ck_game_init(&g, CK_WHITE);
    setup(&g.b, CK_WHITE, "K46", "K45");
    static const int w[] = {41, 36, 31, 26, 21, 16}, k[] = {50, 45, 50, 45, 50, 45};
    int wp = 46, kp = 45, n = 0;
    for (; n < 12 && g.result == CK_ONGOING; n++) {
        if (n % 2 == 0) { play_to(&g, wp, w[n / 2]); wp = w[n / 2]; }
        else { play_to(&g, kp, k[n / 2]); kp = k[n / 2]; }
    }
    CHECK(g.result == CK_DRAW_5 && n == 11);
}

static uint32_t s_rng = 7;
static uint32_t rnd(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
static uint32_t now_ms(void) { return (uint32_t)(clock() / (CLOCKS_PER_SEC / 1000)); }

static void random_games(void)
{
    int most = 0, longest = 0, results[8] = {0};
    for (int n = 0; n < 400; n++) {
        ck_game_t g;
        ck_list_t l;
        ck_game_init(&g, n & 1);
        while (g.result == CK_ONGOING && g.ply < 2000) {
            ck_moves(&g.b, &l);
            CHECK(l.n > 0 && !l.overflow);
            if (l.n > most) most = l.n;
            const ck_move_t *m = &l.m[rnd() % (unsigned)l.n];
            if (ck_popcount(m->cap) > longest) longest = ck_popcount(m->cap);
            int before = 0, after = 0;
            for (int i = 0; i < CK_SQ; i++) before += g.b.sq[i] != 0;
            ck_game_play(&g, m);
            for (int i = 0; i < CK_SQ; i++) after += g.b.sq[i] != 0;
            CHECK(after == before - ck_popcount(m->cap));
            uint8_t pk[CK_PACK];
            ck_board_t u;
            ck_pack(&g.b, pk);
            CHECK(ck_unpack(pk, &u) && !memcmp(&u, &g.b, sizeof(u)));
        }
        CHECK(g.result != CK_ONGOING);
        results[g.result]++;
    }
    printf("  400 random games: %d white, %d black, %d drawn; at most %d moves, %d captures\n",
           results[1], results[2], results[3] + results[4] + results[5] + results[6], most, longest);
    CHECK(most < CK_MAX_MOVES);
}

static void program(void)
{
    ckai_job_t j;
    int wins = 0, losses = 0;
    for (int n = 0; n < 12; n++) { /* the weakest level must still beat random play */
        ck_game_t g;
        ck_list_t l;
        int me = n & 1;
        ck_game_init(&g, CK_WHITE);
        while (g.result == CK_ONGOING) {
            if (g.b.side == me) {
                memset(&j, 0, sizeof(j));
                j.board = g.b;
                j.now_ms = now_ms;
                j.seed = rnd();
                ckai_level(&j, CKAI_EASY);
                ckai_search(&j);
                CHECK(j.found);
                ck_moves(&g.b, &l);
                bool legal = false;
                for (int i = 0; i < l.n; i++) legal |= ck_same(&l.m[i], &j.best);
                CHECK(legal);
                ck_game_play(&g, &j.best);
            } else {
                ck_moves(&g.b, &l);
                ck_game_play(&g, &l.m[rnd() % (unsigned)l.n]);
            }
        }
        if (g.result == (me == CK_WHITE ? CK_WHITE_WINS : CK_BLACK_WINS)) wins++;
        else if (!ck_is_draw(g.result)) losses++;
    }
    printf("  EASY against random play: %d wins, %d losses of 12\n", wins, losses);
    CHECK(wins >= 11 && losses == 0);
    /* does not give a man away for nothing */
    memset(&j, 0, sizeof(j));
    setup(&j.board, CK_WHITE, "33 39 44", "18 12");
    j.now_ms = now_ms;
    j.seed = 5;
    ckai_level(&j, CKAI_MEDIUM);
    ckai_search(&j);
    CHECK(j.found && j.score > 0);
    /* keeps to its time */
    memset(&j, 0, sizeof(j));
    ck_board_init(&j.board, CK_WHITE);
    j.now_ms = now_ms;
    ckai_level(&j, CKAI_HARD);
    j.time_ms = 200;
    uint32_t t0 = now_ms();
    ckai_search(&j);
    CHECK(j.found && now_ms() - t0 < 1000);
    printf("  HARD in 200 ms on this computer: depth %d, %u positions\n", j.depth, j.nodes);
}

void suite_checkers(void);
void suite_checkers(void)
{
    RUN(perft_start);
    RUN(perft_middle);
    RUN(capture_rules);
    RUN(draws);
    RUN(random_games);
    RUN(program);
}
