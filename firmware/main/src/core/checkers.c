#include "checkers.h"
#include <string.h>

int ck_square(int row, int col)
{
    if (row < 0 || row > 9 || col < 0 || col > 9 || ((row + col) & 1) == 0) return -1;
    return row * 5 + col / 2;
}

/* neighbour table, filled on first use */
static int8_t s_nb[CK_SQ][4];
static bool s_nb_ok;

static void nb_init(void)
{
    if (s_nb_ok) return;
    for (int s = 0; s < CK_SQ; s++)
        for (int d = 0; d < 4; d++)
            s_nb[s][d] = (int8_t)ck_square(ck_row(s) + (d < 2 ? -1 : 1), ck_col(s) + ((d & 1) ? 1 : -1));
    s_nb_ok = true;
}

int ck_step(int s, int dir)
{
    nb_init();
    return s_nb[s][dir];
}

void ck_board_init(ck_board_t *b, int first_side)
{
    nb_init();
    for (int s = 0; s < CK_SQ; s++) b->sq[s] = s < 20 ? CK_BM : s >= 30 ? CK_WM : CK_EMPTY;
    b->side = (uint8_t)first_side;
}

int ck_popcount(uint64_t v)
{
    int n = 0;
    for (; v; v &= v - 1) n++;
    return n;
}

/* ------------------------------------------------------ move generator */
typedef struct {
    ck_list_t *l;
    uint8_t sq[CK_SQ]; /* the moving piece is lifted off */
    uint8_t enemy_man, enemy_king;
    bool king;
    int best;          /* longest capture so far */
    ck_move_t cur;
} gen_t;

static void add(gen_t *g, int ncap)
{
    ck_list_t *l = g->l;
    if (ncap > g->best) {
        g->best = ncap;
        l->n = 0;
    }
    /* routes that end alike are one move, the first route is shown */
    for (int i = 0; i < l->n; i++)
        if (ck_same(&l->m[i], &g->cur)) return;
    if (l->n >= CK_MAX_MOVES) {
        l->overflow = true;
        return;
    }
    l->m[l->n++] = g->cur;
}

static void jump(gen_t *g, int from, int ncap)
{
    bool more = false;
    for (int d = 0; d < 4; d++) {
        int s = s_nb[from][d];
        if (g->king)
            while (s >= 0 && g->sq[s] == CK_EMPTY) s = s_nb[s][d];
        if (s < 0 || (g->sq[s] != g->enemy_man && g->sq[s] != g->enemy_king) ||
            ((g->cur.cap >> s) & 1))
            continue;
        int victim = s;
        for (s = s_nb[s][d]; s >= 0 && g->sq[s] == CK_EMPTY; s = s_nb[s][d]) {
            if (g->cur.n >= CK_MAX_PATH) break;
            more = true;
            g->cur.cap |= 1ull << victim;
            g->cur.path[g->cur.n++] = (uint8_t)s;
            jump(g, s, ncap + 1);
            g->cur.n--;
            g->cur.cap &= ~(1ull << victim);
            if (!g->king) break;
        }
    }
    if (!more && ncap > 0 && ncap >= g->best) add(g, ncap);
}

void ck_moves(const ck_board_t *b, ck_list_t *l)
{
    static gen_t s_gen[2]; /* one per core: the program thinks on core 1 */
    extern unsigned ck_core(void);
    gen_t *g = &s_gen[ck_core() & 1u];
    nb_init();
    l->n = 0;
    l->overflow = false;
    g->l = l;
    g->best = 0;
    memcpy(g->sq, b->sq, CK_SQ);
    g->enemy_man = b->side == CK_WHITE ? CK_BM : CK_WM;
    g->enemy_king = b->side == CK_WHITE ? CK_BK : CK_WK;
    for (int s = 0; s < CK_SQ; s++) {
        if (!CK_IS(b->sq[s], b->side)) continue;
        g->king = CK_KING(b->sq[s]);
        g->cur.cap = 0;
        g->cur.n = 1;
        g->cur.path[0] = (uint8_t)s;
        g->sq[s] = CK_EMPTY;
        jump(g, s, 0);
        g->sq[s] = b->sq[s];
    }
    if (g->best > 0) return;
    for (int s = 0; s < CK_SQ; s++) {
        if (!CK_IS(b->sq[s], b->side)) continue;
        bool king = CK_KING(b->sq[s]);
        int d0 = king ? 0 : b->side == CK_WHITE ? 0 : 2, d1 = king ? 4 : d0 + 2;
        for (int d = d0; d < d1; d++)
            for (int t = s_nb[s][d]; t >= 0 && b->sq[t] == CK_EMPTY; t = s_nb[t][d]) {
                g->cur.cap = 0;
                g->cur.n = 2;
                g->cur.path[0] = (uint8_t)s;
                g->cur.path[1] = (uint8_t)t;
                add(g, 0);
                if (!king) break;
            }
    }
}

void ck_apply(ck_board_t *b, const ck_move_t *m)
{
    int from = m->path[0], to = ck_end(m);
    uint8_t p = b->sq[from];
    b->sq[from] = CK_EMPTY;
    for (uint64_t c = m->cap; c; c &= c - 1) {
        int s = 0;
        uint64_t low = c & (~c + 1);
        while (!((low >> s) & 1)) s++;
        b->sq[s] = CK_EMPTY;
    }
    if (p == CK_WM && to < 5) p = CK_WK;
    if (p == CK_BM && to >= 45) p = CK_BK;
    b->sq[to] = p;
    b->side ^= 1;
}

uint32_t ck_hash(const ck_board_t *b)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < CK_SQ; i++) h = (h ^ b->sq[i]) * 16777619u;
    return (h ^ b->side) * 16777619u;
}

/* ---------------------------------------------------------------- game */
void ck_game_init(ck_game_t *g, int first_side)
{
    memset(g, 0, sizeof(*g));
    ck_board_init(&g->b, first_side);
    g->hist[g->nhist++] = ck_hash(&g->b);
}

/* 16 or 5 (moves by each side until a draw), 0 if no such ending */
static int ending_class(const ck_board_t *b)
{
    int men[2] = {0, 0}, kings[2] = {0, 0};
    for (int s = 0; s < CK_SQ; s++) {
        uint8_t p = b->sq[s];
        if (p == CK_EMPTY) continue;
        int side = CK_IS(p, CK_WHITE) ? CK_WHITE : CK_BLACK;
        if (CK_KING(p)) kings[side]++;
        else men[side]++;
    }
    for (int a = 0; a < 2; a++) {
        int o = a ^ 1, n = men[o] + kings[o];
        if (men[a] == 0 && kings[a] == 1 && kings[o] >= 1 && n <= 3) return n == 3 ? 16 : 5;
    }
    return 0;
}

void ck_game_play(ck_game_t *g, const ck_move_t *m)
{
    static ck_list_t next;
    bool king = CK_KING(g->b.sq[m->path[0]]);
    int mover = g->b.side;
    ck_apply(&g->b, m);
    g->ply++;
    if (king && m->cap == 0) {
        g->quiet++;
    } else {
        g->quiet = 0;
        g->nhist = 0;
    }
    uint32_t h = ck_hash(&g->b);
    int same = 1;
    for (int i = 0; i < g->nhist; i++) same += g->hist[i] == h;
    if (g->nhist < sizeof(g->hist) / sizeof(g->hist[0])) g->hist[g->nhist++] = h;

    int cls = ending_class(&g->b);
    if (cls != g->endgame_class) {
        g->endgame_class = (uint8_t)cls;
        g->endgame = 0;
    } else if (cls) {
        g->endgame++;
    }
    ck_moves(&g->b, &next);
    if (next.n == 0) g->result = mover == CK_WHITE ? CK_WHITE_WINS : CK_BLACK_WINS;
    else if (same >= 3) g->result = CK_DRAW_REPEAT;
    else if (g->quiet >= 50) g->result = CK_DRAW_25;
    else if (cls && g->endgame >= 2 * cls) g->result = cls == 16 ? CK_DRAW_16 : CK_DRAW_5;
}

const char *ck_result_name(ck_result_t r)
{
    switch (r) {
    case CK_ONGOING: return "";
    case CK_WHITE_WINS: return "WHITE WINS";
    case CK_BLACK_WINS: return "BLACK WINS";
    case CK_DRAW_REPEAT: return "DRAW: position repeated";
    case CK_DRAW_25: return "DRAW: 25 king moves";
    case CK_DRAW_16: return "DRAW: 16-move ending";
    case CK_DRAW_5: return "DRAW: 5-move ending";
    case CK_DRAW_AGREED: return "DRAW";
    }
    return "?";
}

/* ------------------------------------------------------------- packing */
void ck_pack(const ck_board_t *b, uint8_t out[CK_PACK])
{
    memset(out, 0, CK_PACK);
    for (int bit = 0; bit < CK_SQ * 3; bit++)
        if ((b->sq[bit / 3] >> (bit % 3)) & 1u) out[bit >> 3] |= (uint8_t)(1u << (bit & 7));
    if (b->side) out[CK_PACK - 1] |= 1u << 6; /* bit 150 */
}

bool ck_unpack(const uint8_t in[CK_PACK], ck_board_t *b)
{
    for (int i = 0; i < CK_SQ; i++) {
        unsigned v = 0;
        for (int k = 0; k < 3; k++) {
            int bit = i * 3 + k;
            v |= (unsigned)((in[bit >> 3] >> (bit & 7)) & 1u) << k;
        }
        if (v > CK_BK) return false;
        if ((v == CK_WM && i < 5) || (v == CK_BM && i >= 45)) return false;
        b->sq[i] = (uint8_t)v;
    }
    b->side = (uint8_t)((in[CK_PACK - 1] >> 6) & 1u);
    return true;
}
