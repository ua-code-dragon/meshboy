#include "dots.h"
#include <string.h>

/* scratch of region() */
static uint8_t s_seen[DT_PTS], s_stack[DT_PTS], s_area[DT_PTS];

static bool on_edge(int q)
{
    int x = q % DT_N, y = q / DT_N;
    return x == 0 || y == 0 || x == DT_N - 1 || y == DT_N - 1;
}

/* Dots of this live state among the 8 neighbours of q */
static int near(const uint8_t *p, int q, uint8_t live)
{
    int x = q % DT_N, y = q / DT_N, n = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int ax = x + dx, ay = y + dy;
            if ((dx || dy) && ax >= 0 && ay >= 0 && ax < DT_N && ay < DT_N) n += p[ay * DT_N + ax] == live;
        }
    return n;
}

/* The points 4-connected to `from` that are not live dots `wall`, in
 * s_area[0..n). 0 when they reach the edge: not closed. A 4-connected region
 * is closed by a chain whose dots touch in 8 directions. */
static int region(const uint8_t *p, int from, uint8_t wall)
{
    static const int8_t k_step[4] = {-DT_N, DT_N, -1, 1};
    int top = 0, n = 0;
    memset(s_seen, 0, sizeof(s_seen));
    s_stack[top++] = (uint8_t)from;
    s_seen[from] = 1;
    while (top) {
        int q = s_stack[--top];
        if (on_edge(q)) return 0;
        s_area[n++] = (uint8_t)q;
        for (int k = 0; k < 4; k++) {
            int r = q + k_step[k];
            if (!s_seen[r] && p[r] != wall) {
                s_seen[r] = 1;
                s_stack[top++] = (uint8_t)r;
            }
        }
    }
    return n;
}

/* `side` takes the closed area around `from` if a live dot of the other colour is in it */
static int capture(dt_game_t *g, int from, int side)
{
    uint8_t foe = (uint8_t)(DT_RED + (side ^ 1));
    int n = region(g->p, from, (uint8_t)(DT_RED + side)), got = 0;
    for (int i = 0; i < n; i++) got += g->p[s_area[i]] == foe;
    if (!got) return 0;
    for (int i = 0; i < n; i++) {
        uint8_t *s = &g->p[s_area[i]];
        if (*s == DT_EMPTY) {
            *s = (uint8_t)(DT_AREA_RED + side);
            g->free--;
        } else if (*s == foe) {
            *s = (uint8_t)(DT_RED_TAKEN + (side ^ 1));
        } /* points of an older area stay as they are */
    }
    g->score[side] = (uint8_t)(g->score[side] + got);
    return got;
}

static void finish(dt_game_t *g)
{
    if (g->result != DT_ONGOING || (g->passes < 2 && g->free)) return;
    g->result = g->score[0] > g->score[1] ? DT_RED_WINS : g->score[1] > g->score[0] ? DT_BLUE_WINS : DT_DRAW;
}

void dt_init(dt_game_t *g, int first_side)
{
    static const uint8_t k_cross[4][3] = {{5, 5, DT_RED}, {6, 6, DT_RED}, {6, 5, DT_BLUE}, {5, 6, DT_BLUE}};
    memset(g, 0, sizeof(*g));
    for (int i = 0; i < 4; i++) g->p[k_cross[i][1] * DT_N + k_cross[i][0]] = k_cross[i][2];
    g->free = DT_PTS - 4;
    g->side = (uint8_t)(first_side & 1);
    g->last = DT_NONE;
}

bool dt_legal(const dt_game_t *g, int m)
{
    return g->result == DT_ONGOING && (m == DT_PASS || (m >= 0 && m < DT_PTS && g->p[m] == DT_EMPTY));
}

void dt_play(dt_game_t *g, int m)
{
    int me = g->side;
    g->ply++;
    g->last = (uint8_t)m;
    if (m == DT_PASS) {
        g->passes++;
    } else {
        static const int8_t k_dir[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        uint8_t mine = (uint8_t)(DT_RED + me);
        int x = m % DT_N, y = m / DT_N, got = 0;
        g->passes = 0;
        g->p[m] = mine;
        g->free--;
        if (near(g->p, m, mine) >= 2) /* a chain through m needs two of its dots around */
            for (int k = 0; k < 4; k++) {
                int ax = x + k_dir[k][0], ay = y + k_dir[k][1];
                if (ax >= 0 && ay >= 0 && ax < DT_N && ay < DT_N && g->p[ay * DT_N + ax] != mine)
                    got += capture(g, ay * DT_N + ax, me);
            }
        if (!got) capture(g, m, me ^ 1); /* put into an area the other side has closed */
    }
    g->side ^= 1;
    finish(g);
}

int dt_owner(uint8_t s)
{
    switch (s) {
    case DT_AREA_RED: case DT_BLUE_TAKEN: return DT_SIDE_RED;
    case DT_AREA_BLUE: case DT_RED_TAKEN: return DT_SIDE_BLUE;
    default: return -1;
    }
}

uint32_t dt_hash(const dt_game_t *g)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < DT_PTS; i++) h = (h ^ g->p[i]) * 16777619u;
    h = (h ^ g->side) * 16777619u;
    return (h ^ g->passes) * 16777619u;
}

const char *dt_result_name(dt_result_t r)
{
    static const char *const k[] = {"ongoing", "red wins", "blue wins", "draw"};
    return (unsigned)r < 4 ? k[r] : "?";
}

void dt_pack(const dt_game_t *g, uint8_t out[DT_PACK])
{
    memset(out, 0, DT_PACK);
    for (int i = 0; i < DT_PTS; i++) {
        int b = 3 * i;
        out[b >> 3] |= (uint8_t)(g->p[i] << (b & 7));
        if ((b & 7) > 5) out[(b >> 3) + 1] |= (uint8_t)(g->p[i] >> (8 - (b & 7)));
    }
    out[54] = (uint8_t)(g->side | g->passes << 1);
    out[55] = g->last;
}

bool dt_unpack(const uint8_t in[DT_PACK], dt_game_t *g)
{
    dt_game_t t;
    int dots = 0;
    memset(&t, 0, sizeof(t));
    for (int i = 0; i < DT_PTS; i++) {
        int b = 3 * i;
        unsigned v = ((unsigned)(in[b >> 3] | in[(b >> 3) + 1] << 8) >> (b & 7)) & 7u;
        if (v > DT_BLUE_TAKEN) return false;
        t.p[i] = (uint8_t)v;
        t.free += v == DT_EMPTY;
        t.score[DT_SIDE_RED] += v == DT_BLUE_TAKEN;
        t.score[DT_SIDE_BLUE] += v == DT_RED_TAKEN;
        dots += v == DT_RED || v == DT_BLUE || v >= DT_RED_TAKEN;
    }
    t.side = in[54] & 1;
    t.passes = in[54] >> 1;
    t.last = in[55];
    if (t.passes > 2 || (t.last >= DT_PTS && t.last < DT_NONE)) return false;
    t.ply = (uint16_t)(dots > 4 ? dots - 4 : 0); /* passes are not known here */
    finish(&t);
    *g = t;
    return true;
}

/* ---------------------------------------------------------------- program */
static dt_game_t s_try, s_after;
static int16_t s_val[DT_PTS];

static uint32_t rnd(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

/* What `side` captures with a dot at q, and loses (a dot put into a closed area) */
static int gain(const dt_game_t *g, int q, int side, int *lost)
{
    s_try = *g;
    s_try.side = (uint8_t)side;
    dt_play(&s_try, q);
    if (lost) *lost = s_try.score[side ^ 1] - g->score[side ^ 1];
    return s_try.score[side] - g->score[side];
}

/* The most `side` can capture with one dot, and at how many points it can */
static int best_capture(const dt_game_t *g, int side, int *points)
{
    int best = 0;
    *points = 0;
    for (int q = 0; q < DT_PTS; q++) {
        if (g->p[q] != DT_EMPTY || near(g->p, q, (uint8_t)(DT_RED + side)) < 2) continue;
        int v = gain(g, q, side, NULL);
        *points += v > 0;
        if (v > best) best = v;
    }
    return best;
}

/* Easy: captures when it can, otherwise plays near the dots at random.
 * Medium: also takes the points where the other side would capture (but
 * overlooks one such threat in four), keeps contact, avoids the edge and its
 * own closed areas. Hard: never overlooks a threat, and also looks at the
 * other side's best answer to its 20 best moves, and at its own next captures:
 * two at once cannot both be stopped. */
int dt_ai(const dt_game_t *g, int level, uint32_t seed)
{
    int me = g->side, foe = me ^ 1, best = DT_PASS, bestv = -32768, can_take = 0;
    int noise = level <= 0 ? 40 : level == 1 ? 6 : 3;
    uint8_t mine = (uint8_t)(DT_RED + me), theirs = (uint8_t)(DT_RED + foe);
    uint32_t r = seed | 1u;
    for (int q = 0; q < DT_PTS; q++) {
        s_val[q] = -32768;
        if (g->p[q] != DT_EMPTY) continue;
        int lost, got = gain(g, q, me, &lost), own = near(g->p, q, mine), other = near(g->p, q, theirs);
        int v = 100 * (got - lost) + (int)(rnd(&r) % (2u * (unsigned)noise + 1u)) - noise;
        if (got > can_take) can_take = got;
        if (level <= 0) {
            v += own + other ? 10 : 0;
        } else {
            /* the point the other side needs to capture; medium overlooks one in four */
            if (other >= 2 && (level >= 2 || rnd(&r) % 4)) v += 80 * gain(g, q, foe, NULL);
            v += 4 * other + 2 * own - (own + other ? 0 : 8) - (on_edge(q) ? 6 : 0);
            if (!got && region(g->p, q, mine)) v -= 30; /* inside an own closed area */
        }
        s_val[q] = (int16_t)v;
        if (v > bestv) {
            bestv = v;
            best = q;
        }
    }
    if (g->last == DT_PASS && (g->score[me] >= g->score[foe] || !can_take)) return DT_PASS;
    if (level >= 2 && best != DT_PASS) {
        bestv = -32768;
        for (int k = 0; k < 20; k++) {
            int q = -1;
            for (int i = 0; i < DT_PTS; i++)
                if (s_val[i] > -32768 && (q < 0 || s_val[i] > s_val[q])) q = i;
            if (q < 0) break;
            int threats, dummy;
            s_after = *g;
            dt_play(&s_after, q);
            int reply = best_capture(&s_after, foe, &dummy);
            best_capture(&s_after, me, &threats);
            /* two points to capture at: the other side can close only one */
            int v = s_val[q] - 90 * reply + (threats >= 2 ? 75 : threats ? 25 : 0);
            s_val[q] = -32768;
            if (v > bestv) {
                bestv = v;
                best = q;
            }
        }
    }
    return best;
}
