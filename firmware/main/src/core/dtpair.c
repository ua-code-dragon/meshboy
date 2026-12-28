#include "dtpair.h"

static void begin(void *ctx, uint8_t my_colour, bool i_start)
{
    dtpair_t *p = ctx;
    dt_init(&p->g, i_start ? my_colour : my_colour ^ 1);
    p->my_colour = my_colour;
    p->started = true;
}

bool dtpair_play(dtpair_t *p, gpair_t *gp, int move, uint32_t now)
{
    uint8_t d[5];
    dt_game_t after = p->g;
    if (p->g.side != p->my_colour || !dt_legal(&p->g, move)) return false;
    dt_play(&after, move);
    d[0] = (uint8_t)move;
    wr32(d + 1, dt_hash(&after));
    if (!gp_move(gp, d, sizeof(d), now)) return false;
    p->g = after;
    return true;
}

static bool peer_move(void *ctx, const uint8_t *d, size_t len)
{
    dtpair_t *p = ctx;
    if (len < 5 || p->g.side == p->my_colour || !dt_legal(&p->g, d[0])) return false;
    dt_game_t after = p->g;
    dt_play(&after, d[0]);
    if (dt_hash(&after) != rd32(d + 1)) return false; /* the boards differed before */
    p->g = after;
    return true;
}

static bool is_over(void *ctx)
{
    return ((dtpair_t *)ctx)->g.result != DT_ONGOING;
}

static size_t save(void *ctx, uint8_t *out, size_t cap)
{
    if (cap < DT_PACK) return 0;
    dt_pack(&((dtpair_t *)ctx)->g, out);
    return DT_PACK;
}

static bool load(void *ctx, const uint8_t *in, size_t len, uint8_t my_colour)
{
    dtpair_t *p = ctx;
    if (len < DT_PACK || my_colour > 1 || !dt_unpack(in, &p->g)) return false;
    p->my_colour = my_colour;
    p->started = true;
    return true;
}

void dtpair_rules(gp_rules_t *out, dtpair_t *p)
{
    *out = (gp_rules_t){MBG_DOTS, DTPAIR_VERSION, "DOTS", p, begin, peer_move, is_over, save, load};
}
