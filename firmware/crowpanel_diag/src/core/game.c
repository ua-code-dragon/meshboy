#include "game.h"
#include <string.h>

#define MASK (GM_RING - 1)
#define START_SAFE 36      /* flat, empty columns at the start of a stage */
#define END_COLS 60        /* open approach to the relay */
#define FLOOR_MAX (GM_H - 20)
#define RELAY_FLOOR GM_START_FLOOR

enum { SEC_OPEN = 0, SEC_CAVE, SEC_NARROW };

static const int8_t k_size[GO_NTYPES][2] = {
    [GO_SHOT] = {8, 2},    [GO_BOMB] = {4, 4},   [GO_JAMMER] = {16, 20}, [GO_ROCKET] = {12, 24},
    [GO_DRONE] = {16, 16}, [GO_RELAY] = {20, 48}, [GO_BOOM] = {24, 24},
};

static uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static int rr(uint32_t *s, int lo, int hi)
{
    if (hi <= lo) return lo;
    return lo + (int)(rnd(s) % (uint32_t)(hi - lo + 1));
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

int game_min_gap(int stage)
{
    int g = 150 - 14 * (stage - 1);
    return g < 72 ? 72 : g;
}

int game_max_slope(int stage)
{
    return stage >= 3 ? 4 : 3;
}

int game_points(gm_type_t t, bool flying)
{
    switch (t) {
    case GO_JAMMER: return 100;
    case GO_ROCKET: return flying ? 150 : 50;
    case GO_DRONE: return 200;
    default: return 0;
    }
}

int game_ceil(const game_t *g, int col)
{
    return g->ceil[(uint32_t)(g->scroll + col) & MASK];
}

int game_floor(const game_t *g, int col)
{
    return g->floor[(uint32_t)(g->scroll + col) & MASK];
}

bool game_rock_at(const game_t *g, int x, int y)
{
    if (x < 0 || x >= GM_W) {
        return false;
    }
    int col = x / GM_CW;
    return y < game_ceil(g, col) || y >= game_floor(g, col);
}

int game_spawn(game_t *g, gm_type_t t, int x, int y)
{
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        gm_obj_t *o = &g->obj[i];
        if (o->type == GO_NONE) {
            memset(o, 0, sizeof(*o));
            o->type = (uint8_t)t;
            o->x = (int16_t)x;
            o->y = (int16_t)y;
            o->w = k_size[t][0];
            o->h = k_size[t][1];
            return i;
        }
    }
    return -1;
}

int game_count(const game_t *g, gm_type_t t)
{
    int n = 0;
    for (int i = 0; i < GM_MAX_OBJ; i++) n += g->obj[i].type == t;
    return n;
}

static void boom_at(game_t *g, int cx, int cy)
{
    game_spawn(g, GO_BOOM, cx - 12, cy - 12);
    g->events |= GE_BOOM;
}

/* ------------------------------------------------------------ terrain */
static void pick_targets(game_t *g)
{
    gm_gen_t *s = &g->gen;
    int gap = game_min_gap(g->stage);
    switch (s->sec) {
    case SEC_OPEN:
        s->tc = 0;
        s->tf = (int16_t)rr(&s->rng, 150, FLOOR_MAX);
        break;
    case SEC_CAVE: {
        s->tc = (int16_t)rr(&s->rng, 16, 100);
        int lo = s->tc + gap + 10;
        s->tf = (int16_t)rr(&s->rng, lo < FLOOR_MAX ? lo : FLOOR_MAX, FLOOR_MAX);
        if (s->tf - s->tc < gap) s->tc = (int16_t)(s->tf - gap);
        break;
    }
    default: { /* SEC_NARROW */
        int gg = gap + rr(&s->rng, 0, 16);
        int ctr = rr(&s->rng, 8 + gg / 2, FLOOR_MAX - (gg - gg / 2));
        s->tc = (int16_t)(ctr - gg / 2);
        s->tf = (int16_t)(s->tc + gg);
        break;
    }
    }
    s->wiggle = (int16_t)rr(&s->rng, 12, 30);
}

static void new_section(game_t *g)
{
    gm_gen_t *s = &g->gen;
    int r = rr(&s->rng, 0, 99);
    if (r < 30) s->sec = SEC_OPEN;
    else if (r < 75 || g->stage < 2) s->sec = SEC_CAVE;
    else s->sec = SEC_NARROW;
    s->sec_left = (int16_t)rr(&s->rng, 40, 110);
    pick_targets(g);
}

static void spawn_ground(game_t *g, int x, int floor_y)
{
    gm_gen_t *s = &g->gen;
    gm_type_t t = rr(&s->rng, 0, 99) < 55 ? GO_ROCKET : GO_JAMMER;
    int i = game_spawn(g, t, x, floor_y - k_size[t][1]);
    if (i >= 0 && t == GO_ROCKET) {
        g->obj[i].aux = (int16_t)rr(&s->rng, 110, 190);
    }
}

/* Generate world column w (always the next one) and its spawns. The new
 * column appears at screen x (w - scroll) * GM_CW. */
static void gen_column(game_t *g, int32_t w)
{
    gm_gen_t *s = &g->gen;
    int slope = game_max_slope(g->stage), gap = game_min_gap(g->stage);
    bool start = w < START_SAFE;
    bool end = w >= g->stage_len - END_COLS;
    if (start) {
        s->tc = 0;
        s->tf = GM_START_FLOOR;
    } else if (end) {
        s->tc = 0;
        s->tf = RELAY_FLOOR;
        s->flat_left = 0;
        s->spawn_in = 0;
    } else if (--s->sec_left <= 0) {
        new_section(g);
    } else if (--s->wiggle <= 0) {
        pick_targets(g);
    }
    /* rate-limited approach that keeps the gap (see unit tests) */
    int f = s->f;
    if (s->flat_left > 0) {
        s->flat_left--;
    } else {
        f += clampi(s->tf - f, -slope, slope);
    }
    if (f < s->c + gap) f = s->c + gap;
    int c = s->c + clampi(s->tc - s->c, -slope, slope);
    if (c > f - gap) c = f - gap;
    if (c < 0) c = 0;
    s->c = (int16_t)c;
    s->f = (int16_t)f;
    g->ceil[(uint32_t)w & MASK] = (uint16_t)c;
    g->floor[(uint32_t)w & MASK] = (uint16_t)f;

    int x = (int)(w - g->scroll) * GM_CW;
    if (end) {
        if (!s->relay_done && w >= g->stage_len - END_COLS / 2) {
            game_spawn(g, GO_RELAY, x, RELAY_FLOOR - k_size[GO_RELAY][1]);
            s->relay_done = true;
        }
        return;
    }
    if (start || !g->enemies) {
        return;
    }
    if (s->spawn_in > 0 && --s->spawn_in == 0) {
        spawn_ground(g, x, f); /* inside a flat run: floor stays f under it */
    } else if (s->flat_left == 0 && w < g->stage_len - END_COLS - 20 &&
               rr(&s->rng, 0, 99) < 5 + 2 * g->stage) {
        s->flat_left = (int16_t)rr(&s->rng, 10, 14);
        s->spawn_in = 3;
    }
    if (rr(&s->rng, 0, 999) < 6 + 4 * g->stage && f - c >= gap) {
        int i = game_spawn(g, GO_DRONE, x, (c + f) / 2 - 8);
        if (i >= 0) g->obj[i].vy = (int8_t)(rr(&s->rng, 0, 1) ? 2 : -2);
    }
}

void game_restart_stage(game_t *g)
{
    memset(g->obj, 0, sizeof(g->obj));
    memset(&g->gen, 0, sizeof(g->gen));
    g->scroll = 0;
    g->stage_len = 700 + 100 * (g->stage - 1);
    if (g->stage_len > 1300) g->stage_len = 1300;
    g->gen.rng = g->seed ^ (0x9E3779B9u * (uint32_t)g->stage);
    if (!g->gen.rng) g->gen.rng = 1;
    g->gen.c = 0;
    g->gen.f = GM_START_FLOOR;
    g->gen.sec = SEC_OPEN;
    g->gen.sec_left = 1;
    for (int32_t w = 0; w < GM_COLS; w++) {
        gen_column(g, w);
    }
    g->ship_y = (GM_START_FLOOR - GM_SHIP_H) / 2;
    g->fire_cd = 0;
    g->bomb_cd = 0;
    g->events |= GE_RESET | GE_HUD | GE_STATE;
}

void game_init(game_t *g, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->seed = seed ? seed : 1;
    g->st = GS_TITLE;
    g->stage = 1;
    g->lives = GM_LIVES;
    g->autofire = true;
    g->enemies = true;
}

void game_new(game_t *g)
{
    g->stage = 1;
    g->lives = GM_LIVES;
    g->score = 0;
    g->kills = 0;
    g->st = GS_PLAY;
    game_restart_stage(g);
}

/* ------------------------------------------------------------ objects */
static void kill(gm_obj_t *o)
{
    o->type = GO_NONE;
}

static void update_objects(game_t *g, bool scrolling)
{
    int dx = scrolling ? GM_CW : 0;
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        gm_obj_t *o = &g->obj[i];
        switch (o->type) {
        case GO_SHOT:
            o->x += 14;
            if (o->x >= GM_W || game_rock_at(g, o->x + o->w - 1, o->y)) kill(o);
            continue;
        case GO_BOMB:
            o->x += o->vx;
            o->vy = (int8_t)(o->vy < 9 ? o->vy + 1 : 9);
            o->y += o->vy;
            if (o->x >= GM_W) {
                kill(o);
            } else if (o->y + o->h >= GM_H || game_rock_at(g, o->x + 2, o->y + o->h - 1)) {
                boom_at(g, o->x + 2, o->y + o->h - 2);
                kill(o);
            }
            continue;
        case GO_JAMMER:
        case GO_RELAY:
            o->x -= dx;
            break;
        case GO_ROCKET:
            o->x -= dx;
            if (!o->state && g->st == GS_PLAY && o->x - GM_SHIP_X < o->aux) {
                o->state = 1;
                o->vy = -2;
            }
            if (o->state) {
                o->vy = (int8_t)(o->vy > -8 ? o->vy - 1 : -8);
                o->y += o->vy;
                if (o->y + o->h <= 0) {
                    kill(o);
                    continue;
                }
                if (game_rock_at(g, o->x + o->w / 2, o->y)) {
                    boom_at(g, o->x + o->w / 2, o->y + 4);
                    kill(o);
                    continue;
                }
            }
            break;
        case GO_DRONE: {
            o->x -= dx;
            o->y += o->vy;
            int col = clampi((o->x + o->w / 2) / GM_CW, 0, GM_COLS - 1);
            int lo = game_ceil(g, col) + 6, hi = game_floor(g, col) - 6 - o->h;
            if (lo > hi) {
                o->y = (int16_t)((lo + hi) / 2);
            } else if (o->y < lo) {
                o->y = (int16_t)lo;
                o->vy = 2;
            } else if (o->y > hi) {
                o->y = (int16_t)hi;
                o->vy = -2;
            }
            break;
        }
        case GO_BOOM:
            o->x -= dx;
            if (++o->aux >= 10) kill(o);
            break;
        default:
            continue;
        }
        if (o->x + o->w <= 0) kill(o);
    }
}

static bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static bool is_target(uint8_t t)
{
    return t == GO_JAMMER || t == GO_ROCKET || t == GO_DRONE;
}

static void crash(game_t *g)
{
    if (g->invulnerable || g->st != GS_PLAY) return;
    g->st = GS_DYING;
    g->timer = 45;
    boom_at(g, GM_SHIP_X + GM_SHIP_W / 2, g->ship_y + GM_SHIP_H / 2);
    g->events |= GE_CRASH | GE_STATE;
}

static void collisions(game_t *g)
{
    /* weapons vs targets */
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        gm_obj_t *w = &g->obj[i];
        if (w->type != GO_SHOT && w->type != GO_BOMB) continue;
        for (int j = 0; j < GM_MAX_OBJ; j++) {
            gm_obj_t *t = &g->obj[j];
            if (!is_target(t->type) || !overlap(w->x, w->y, w->w, w->h, t->x, t->y, t->w, t->h)) {
                continue;
            }
            g->score += (uint32_t)game_points((gm_type_t)t->type, t->state != 0);
            g->kills++;
            g->events |= GE_HUD;
            kill(w);
            kill(t);
            boom_at(g, t->x + t->w / 2, t->y + t->h / 2);
            break;
        }
    }
    /* ship (slightly forgiving hitbox) */
    int sx = GM_SHIP_X + 2, sy = g->ship_y + 2, sw = GM_SHIP_W - 4, sh = GM_SHIP_H - 4;
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        gm_obj_t *t = &g->obj[i];
        if ((is_target(t->type) || t->type == GO_RELAY) &&
            overlap(sx, sy, sw, sh, t->x, t->y, t->w, t->h)) {
            crash(g);
            return;
        }
    }
    for (int x = sx;; x += GM_CW) {
        if (x > sx + sw - 1) x = sx + sw - 1;
        if (game_rock_at(g, x, sy) || game_rock_at(g, x, sy + sh - 1)) {
            crash(g);
            return;
        }
        if (x == sx + sw - 1) break;
    }
    /* flew past the relay mast: stage clear */
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        gm_obj_t *t = &g->obj[i];
        if (t->type == GO_RELAY && t->x + t->w < GM_SHIP_X) {
            g->st = GS_CLEAR;
            g->timer = 50;
            g->score += 1000u * (uint32_t)g->stage;
            g->events |= GE_CLEAR | GE_STATE | GE_HUD;
            return;
        }
    }
}

void game_step(game_t *g, const gm_input_t *in)
{
    g->events = 0;
    g->frame++;
    switch (g->st) {
    case GS_TITLE:
        if (in->start) game_new(g);
        return;
    case GS_OVER:
        if (g->timer) {
            g->timer--;
        } else if (in->start) {
            g->st = GS_TITLE;
            g->events |= GE_STATE;
        }
        return;
    case GS_PAUSED:
        if (in->pause) {
            g->st = GS_PLAY;
            g->events |= GE_STATE | GE_RESET;
        }
        return;
    case GS_DYING:
        update_objects(g, false);
        if (--g->timer == 0) {
            g->lives--;
            g->events |= GE_HUD;
            if (g->lives <= 0) {
                g->st = GS_OVER;
                g->timer = 25; /* ignore keys briefly so a held key does not skip */
                if (g->score > g->hi) g->hi = g->score;
                g->events |= GE_STATE;
            } else {
                g->st = GS_PLAY;
                game_restart_stage(g);
            }
        }
        return;
    case GS_CLEAR:
        if (--g->timer == 0) {
            g->stage++;
            g->st = GS_PLAY;
            game_restart_stage(g);
        }
        return;
    case GS_PLAY:
        break;
    }
    if (in->pause) {
        g->st = GS_PAUSED;
        g->events |= GE_STATE;
        return;
    }
    int dy = (in->down ? GM_SHIP_SPEED : 0) - (in->up ? GM_SHIP_SPEED : 0);
    g->ship_y = (int16_t)clampi(g->ship_y + dy, 0, GM_H - GM_SHIP_H);

    g->scroll++;
    gen_column(g, g->scroll + GM_COLS - 1);

    if (g->fire_cd) g->fire_cd--;
    if (g->bomb_cd) g->bomb_cd--;
    if ((in->fire || g->autofire) && !g->fire_cd && game_count(g, GO_SHOT) < 4) {
        if (game_spawn(g, GO_SHOT, GM_SHIP_X + GM_SHIP_W, g->ship_y + 7) >= 0) {
            g->fire_cd = 6;
            g->events |= GE_SHOT;
        }
    }
    if ((in->bomb || in->bomb_press) && !g->bomb_cd && game_count(g, GO_BOMB) < 2) {
        int i = game_spawn(g, GO_BOMB, GM_SHIP_X + 10, g->ship_y + GM_SHIP_H);
        if (i >= 0) {
            g->obj[i].vx = 2;
            g->obj[i].vy = 1;
            g->bomb_cd = 12;
            g->events |= GE_BOMB;
        }
    }
    update_objects(g, true);
    collisions(g);
}
