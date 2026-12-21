#include "ckai.h"
#include <string.h>

#define PLIES 16
#define INF 30000
#define WIN 20000

/* One compact list per ply: 48 moves are plenty for choosing a move, and
 * legality is always decided by the full list at the root. */
#define AI_MOVES 48
typedef uint64_t am_t; /* bits 0..49 captured squares, 50..55 from, 56..61 to */
#define AM_CAP(m) ((m) & ((1ull << 50) - 1))
static am_t s_m[PLIES][AI_MOVES];
static ck_list_t s_list; /* scratch of the generator */
static ckai_job_t *s_j;
static bool s_abort;

void ckai_level(ckai_job_t *j, int level)
{
    static const uint8_t depth[CKAI_LEVELS] = {2, 4, 12};
    static const uint16_t ms[CKAI_LEVELS] = {1500, 3000, 6000};
    if (level < 0 || level >= CKAI_LEVELS) level = CKAI_MEDIUM;
    j->max_depth = depth[level];
    j->time_ms = ms[level];
}

const char *ckai_level_name(int level)
{
    static const char *const k[CKAI_LEVELS] = {"EASY", "MEDIUM", "HARD"};
    return level >= 0 && level < CKAI_LEVELS ? k[level] : "?";
}

static int evaluate(const ck_board_t *b)
{
    int v = 0, n[2] = {0, 0};
    for (int s = 0; s < CK_SQ; s++) {
        uint8_t p = b->sq[s];
        if (p == CK_EMPTY) continue;
        bool white = p & 1;
        int row = ck_row(s), col = ck_col(s), x;
        n[white ? 0 : 1]++;
        if (CK_KING(p)) {
            x = 300;
        } else {
            int adv = white ? 9 - row : row;
            x = 100 + adv * 2 + (adv >= 7 ? 8 : 0);
            if (adv == 0) x += 6;                        /* guards the back row */
            if (col >= 3 && col <= 6 && row >= 3 && row <= 6) x += 4; /* centre */
            if (col == 0 || col == 9) x -= 2;
        }
        v += white ? x : -x;
    }
    /* exchange pieces when ahead */
    int total = n[0] + n[1];
    if (total) v += (n[0] - n[1]) * 40 / total;
    return b->side == CK_WHITE ? v : -v;
}

static bool out_of_time(uint32_t t0)
{
    if (s_j->stop) return true;
    return (s_j->nodes & 63u) == 0 && s_j->now_ms() - t0 > s_j->time_ms;
}

static void play(const ck_board_t *b, am_t m, ck_board_t *out)
{
    ck_move_t mv;
    mv.cap = AM_CAP(m);
    mv.n = 2;
    mv.path[0] = (uint8_t)((m >> 50) & 63u);
    mv.path[1] = (uint8_t)((m >> 56) & 63u);
    *out = *b;
    ck_apply(out, &mv);
}

static int gen(const ck_board_t *b, am_t *m, bool *capture)
{
    ck_moves(b, &s_list);
    int n = s_list.n < AI_MOVES ? s_list.n : AI_MOVES;
    for (int i = 0; i < n; i++)
        m[i] = s_list.m[i].cap | ((am_t)s_list.m[i].path[0] << 50) |
               ((am_t)ck_end(&s_list.m[i]) << 56);
    *capture = n > 0 && AM_CAP(m[0]) != 0;
    return n;
}

static int search(const ck_board_t *b, int depth, int ply, int alpha, int beta, uint32_t t0)
{
    s_j->nodes++;
    if (s_abort || out_of_time(t0)) {
        s_abort = true;
        return 0;
    }
    if (ply >= PLIES - 1) return evaluate(b);
    bool capture;
    int n = gen(b, s_m[ply], &capture);
    if (n == 0) return -WIN + ply;
    if (depth <= 0 && !capture) return evaluate(b); /* quiet position only */
    int best = -INF;
    for (int i = 0; i < n; i++) {
        ck_board_t c;
        play(b, s_m[ply][i], &c);
        /* a forced single capture does not cost depth */
        int v = -search(&c, depth - (capture && n == 1 ? 0 : 1), ply + 1, -beta, -alpha, t0);
        if (s_abort) return 0;
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    return best;
}

static void search_root(ckai_job_t *j)
{
    static ck_list_t root;
    uint32_t t0 = j->now_ms(), rng = j->seed | 1u;
    s_j = j;
    s_abort = false;
    j->found = false;
    j->nodes = 0;
    j->depth = 0;
    j->score = 0;
    ck_moves(&j->board, &root);
    if (root.n == 0) return;
    for (int i = root.n - 1; i > 0; i--) { /* shuffle: variety between equal moves */
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int k = (int)(rng % (uint32_t)(i + 1));
        ck_move_t t = root.m[i];
        root.m[i] = root.m[k];
        root.m[k] = t;
    }
    j->best = root.m[0];
    j->found = true;
    if (root.n == 1) return;
    for (int depth = 1; depth <= j->max_depth; depth++) {
        int alpha = -INF, best = -1;
        for (int i = 0; i < root.n; i++) {
            ck_board_t c = j->board;
            ck_apply(&c, &root.m[i]);
            int v = -search(&c, depth - 1, 1, -INF, -alpha, t0);
            if (s_abort) break;
            if (v > alpha) {
                alpha = v;
                best = i;
            }
        }
        if (s_abort) break; /* keep the result of the last complete depth */
        j->best = root.m[best];
        j->score = alpha;
        j->depth = depth;
        if (alpha > WIN - 100 || alpha < -WIN + 100) break;
        /* best move first in the next round */
        ck_move_t t = root.m[best];
        for (int i = best; i > 0; i--) root.m[i] = root.m[i - 1];
        root.m[0] = t;
    }
}

void ckai_search(ckai_job_t *j)
{
    uint32_t t0 = j->now_ms();
    search_root(j);
    j->took_ms = j->now_ms() - t0;
}
