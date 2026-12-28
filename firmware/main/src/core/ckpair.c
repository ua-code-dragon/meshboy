#include "ckpair.h"
#include <string.h>

static ck_list_t s_legal; /* scratch, main loop only */

static void begin(void *ctx, uint8_t my_colour, bool i_start)
{
    ckpair_t *p = ctx;
    ck_game_init(&p->g, i_start ? my_colour : my_colour ^ 1);
    p->my_colour = my_colour;
    p->started = true;
    p->last.n = 0;
}

size_t ckpair_encode(const ck_move_t *m, const ck_board_t *after, uint8_t *out, size_t cap)
{
    int nc = ck_popcount(m->cap);
    if (cap < (size_t)(7 + nc)) return 0;
    out[0] = m->path[0];
    out[1] = (uint8_t)ck_end(m);
    out[2] = (uint8_t)nc;
    int o = 3;
    for (int s = 0; s < CK_SQ; s++)
        if ((m->cap >> s) & 1) out[o++] = (uint8_t)s;
    wr32(out + o, ck_hash(after));
    return (size_t)o + 4;
}

bool ckpair_play(ckpair_t *p, gpair_t *gp, const ck_move_t *m, uint32_t now)
{
    uint8_t d[GP_DATA_MAX];
    ck_board_t after = p->g.b;
    ck_apply(&after, m);
    size_t n = ckpair_encode(m, &after, d, sizeof(d));
    if (!n || p->g.b.side != p->my_colour || !gp_move(gp, d, n, now)) return false;
    p->last = *m;
    ck_game_play(&p->g, m);
    return true;
}

static bool peer_move(void *ctx, const uint8_t *d, size_t len)
{
    ckpair_t *p = ctx;
    if (len < 7 || d[2] > 20 || len < (size_t)(7 + d[2])) return false;
    if (p->g.result != CK_ONGOING || p->g.b.side == p->my_colour) return false;
    uint64_t cap = 0;
    for (int i = 0; i < d[2]; i++) {
        if (d[3 + i] >= CK_SQ) return false;
        cap |= 1ull << d[3 + i];
    }
    uint32_t want = rd32(d + 3 + d[2]);
    ck_moves(&p->g.b, &s_legal);
    for (int i = 0; i < s_legal.n; i++) {
        const ck_move_t *m = &s_legal.m[i];
        if (m->path[0] != d[0] || ck_end(m) != d[1] || m->cap != cap) continue;
        ck_board_t after = p->g.b;
        ck_apply(&after, m);
        if (ck_hash(&after) != want) return false; /* the boards differed before */
        p->last = *m;
        ck_game_play(&p->g, m);
        return true;
    }
    return false;
}

static bool is_over(void *ctx)
{
    return ((ckpair_t *)ctx)->g.result != CK_ONGOING;
}

static size_t save(void *ctx, uint8_t *out, size_t cap)
{
    const ckpair_t *p = ctx;
    if (cap < CK_PACK + 6) return 0;
    ck_pack(&p->g.b, out);
    uint8_t *q = out + CK_PACK;
    q[0] = p->g.quiet;
    q[1] = p->g.endgame;
    q[2] = p->g.endgame_class;
    q[3] = (uint8_t)p->g.result;
    q[4] = p->last.n ? p->last.path[0] : 255;
    q[5] = p->last.n ? (uint8_t)ck_end(&p->last) : 255;
    return CK_PACK + 6;
}

static bool load(void *ctx, const uint8_t *in, size_t len, uint8_t my_colour)
{
    ckpair_t *p = ctx;
    ck_board_t b;
    if (len < CK_PACK + 6 || my_colour > 1 || !ck_unpack(in, &b)) return false;
    const uint8_t *q = in + CK_PACK;
    if (q[3] > CK_DRAW_AGREED) return false;
    memset(&p->g, 0, sizeof(p->g));
    p->g.b = b;
    p->g.quiet = q[0] < 50 ? q[0] : 49;
    p->g.endgame = q[1];
    p->g.endgame_class = q[2];
    p->g.result = (ck_result_t)q[3];
    p->g.hist[p->g.nhist++] = ck_hash(&b); /* earlier repetitions are not known here */
    p->my_colour = my_colour;
    p->started = true;
    p->last.n = 0;
    if (q[4] < CK_SQ && q[5] < CK_SQ) {
        p->last.n = 2;
        p->last.cap = 0;
        p->last.path[0] = q[4];
        p->last.path[1] = q[5];
    }
    return true;
}

void ckpair_rules(gp_rules_t *out, ckpair_t *p)
{
    *out = (gp_rules_t){MBG_CHECKERS100, CKPAIR_VERSION, "CHECKERS 100", p,
                        begin, peer_move, is_over, save, load};
}
