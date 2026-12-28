#include "bricks.h"
#include <string.h>

#define FX 256                /* 1 px */
#define SUBSTEP (3 * FX)      /* longest move between two checks, less than a ball */
#define BONUS_ONE_IN 5        /* bricks */
#define CLEAR_FRAMES 75
#define OVER_FRAMES 40        /* a key still held does not start the next game */

/* ------------------------------------------------------------- stages */
static uint32_t mix(uint32_t a, uint32_t b)
{
    a ^= b * 0x9E3779B9u;
    a ^= a >> 16; a *= 0x85EBCA6Bu;
    a ^= a >> 13; a *= 0xC2B2AE35u;
    return a ^ (a >> 16);
}

static int count(const uint16_t row[BR_ROWS])
{
    int n = 0;
    for (int r = 0; r < BR_ROWS; r++)
        for (unsigned b = row[r]; b; b &= b - 1) n++;
    return n;
}

/* Random rows, the right half a mirror of the left one. More rows later on. */
int br_level(uint32_t seed, int stage, uint16_t row[BR_ROWS])
{
    uint32_t h = mix(seed, (uint32_t)stage);
    int n = 3 + (stage - 1) / 2 + (int)(h & 1u);
    if (n > BR_ROWS) n = BR_ROWS;
    memset(row, 0, BR_ROWS * sizeof(row[0]));
    for (int r = 0; r < n; r++) {
        uint32_t k = mix(h, (uint32_t)r + 1u);
        /* every fourth row is full, in the others 3 of 4 bricks are there */
        unsigned half = k & 3u ? (k >> 8 | k >> 16) & 0x3Fu : 0x3Fu;
        for (int c = 0; c < BR_COLS / 2; c++)
            if (half >> c & 1u) row[r] |= (uint16_t)(1u << c | 1u << (BR_COLS - 1 - c));
    }
    for (int r = 0; r < n && count(row) < 7 * n; r++) row[r] = (1u << BR_COLS) - 1u;
    return count(row);
}

br_bonus_t br_bonus_at(uint32_t seed, int stage, int r, int c)
{
    uint32_t h = mix(mix(seed, (uint32_t)stage), (uint32_t)(100 + r * BR_COLS + c));
    if (h % BONUS_ONE_IN) return BRB_NONE;
    return h >> 16 & 1u ? BRB_MULTI : BRB_WIDE;
}

int br_speed(int stage)
{
    int s = 9 * FX / 2 + 48 * (stage - 1); /* 225 px a second, later 350 */
    return s < 7 * FX ? s : 7 * FX;
}

int br_balls(const br_t *g)
{
    int n = 0;
    for (int i = 0; i < BR_BALLS; i++) n += g->ball[i].on;
    return n;
}

/* ------------------------------------------------------------- helpers */
static void set_state(br_t *g, br_state_t st)
{
    g->st = st;
    g->events |= BRE_STATE;
}

static void add_score(br_t *g, int points)
{
    g->score += (uint32_t)points;
    if (g->score > g->hi) g->hi = g->score;
    g->events |= BRE_HUD;
}

static int32_t isqrt(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t b = 1u << 30; b; b >>= 2) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else r >>= 1;
    }
    return (int32_t)r;
}

/* At most 60 degrees from the vertical: a ball never crawls along a wall.
 * The speed is the same in every direction. */
static int32_t max_vx(int speed)
{
    return speed * 222 / 256;
}

static void set_dir(br_ball_t *b, int speed, int32_t vx, bool up)
{
    int32_t lim = max_vx(speed);
    if (vx > lim) vx = lim;
    if (vx < -lim) vx = -lim;
    int32_t vy = isqrt((uint32_t)(speed * speed - vx * vx));
    b->vx = vx;
    b->vy = up ? -vy : vy;
}

static void set_pad(br_t *g, int x)
{
    if (x > BR_W - g->pad_w) x = BR_W - g->pad_w;
    g->pad_x = (int16_t)(x < 0 ? 0 : x);
}

static void set_width(br_t *g, int w)
{
    int middle = g->pad_x + g->pad_w / 2;
    g->pad_w = (int16_t)w;
    set_pad(g, middle - w / 2);
}

static void rest_ball(br_t *g)
{
    g->ball[0].x = (g->pad_x + (g->pad_w - BR_BALL) / 2) * FX;
    g->ball[0].y = (BR_PAD_Y - BR_BALL) * FX;
}

static void ready(br_t *g)
{
    memset(g->ball, 0, sizeof(g->ball));
    memset(g->fall, 0, sizeof(g->fall));
    g->wide = 0;
    set_width(g, BR_PAD_W);
    g->ball[0].on = true;
    rest_ball(g);
    set_state(g, BRS_READY);
}

static void start_stage(br_t *g)
{
    g->left = br_level(g->seed, g->stage, g->row);
    g->events |= BRE_RESET | BRE_HUD;
    ready(g);
}

/* --------------------------------------------------------------- moves */
static void move_pad(br_t *g, const br_input_t *in)
{
    int from = g->pad_x, dx = in->dir * BR_PAD_SPEED;
    if (in->target >= 0) {
        dx = in->target - g->pad_w / 2 - from;
        if (dx > BR_PAD_DRAG) dx = BR_PAD_DRAG;
        if (dx < -BR_PAD_DRAG) dx = -BR_PAD_DRAG;
    }
    set_pad(g, from + dx);
    if (g->pad_x != from) g->pad_dir = g->pad_x > from ? 1 : -1;
}

static void drop_bonus(br_t *g, int r, int c)
{
    br_bonus_t t = br_bonus_at(g->seed, g->stage, r, c);
    for (int i = 0; t && i < BR_BONUSES; i++) {
        if (g->fall[i].type) continue;
        g->fall[i] = (br_fall_t){(uint8_t)t, (int16_t)(c * BR_CW + (BR_CW - BR_BONUS_W) / 2),
                                 (int16_t)(BR_TOP + r * BR_CH + (BR_CH - BR_BONUS_H) / 2)};
        return;
    }
}

static int overlap(int a, int b, int len) /* of a ball at a and a cell of this length at b */
{
    int lo = a > b ? a : b, hi = a + BR_BALL < b + len ? a + BR_BALL : b + len;
    return hi - lo;
}

/* A ball at this place breaks the one brick it covers most. */
static bool hit_brick(br_t *g, int32_t fx, int32_t fy)
{
    int x = fx / FX, y = fy / FX, best = 0, br = 0, bc = 0;
    if (y >= BR_BOTTOM || y + BR_BALL <= BR_TOP) return false;
    for (int c = x / BR_CW; c <= (x + BR_BALL - 1) / BR_CW && c < BR_COLS; c++)
        for (int r = 0; r < BR_ROWS; r++) {
            int w = overlap(x, c * BR_CW, BR_CW), h = overlap(y, BR_TOP + r * BR_CH, BR_CH);
            if (!(g->row[r] >> c & 1u) || h <= 0 || w * h <= best) continue;
            best = w * h;
            br = r;
            bc = c;
        }
    if (!best) return false;
    g->row[br] &= (uint16_t)~(1u << bc);
    g->left--;
    g->events |= BRE_BRICK;
    add_score(g, 10);
    drop_bonus(g, br, bc);
    return true;
}

/* One axis after the other, in moves shorter than a ball: no brick is passed
 * unseen, and a ball never stops inside one. */
static void move_ball(br_t *g, br_ball_t *b)
{
    int32_t fast = b->vx < 0 ? -b->vx : b->vx, vy = b->vy < 0 ? -b->vy : b->vy;
    if (vy > fast) fast = vy;
    int n = (int)((fast + SUBSTEP - 1) / SUBSTEP);
    for (int i = 0; i < n && b->on && g->left; i++) {
        /* a part of the speed, so that the parts add up to the whole */
        int32_t dx = b->vx * (i + 1) / n - b->vx * i / n, dy = b->vy * (i + 1) / n - b->vy * i / n;
        int32_t x = b->x + dx;
        if (x < 0 || x > (BR_W - BR_BALL) * FX) {
            x = x < 0 ? 0 : (BR_W - BR_BALL) * FX;
            b->vx = -b->vx;
        }
        if (hit_brick(g, x, b->y)) b->vx = -b->vx;
        else b->x = x;
        if (!g->left) return;

        int32_t y = b->y + dy;
        if (y < 0) {
            y = 0;
            b->vy = -b->vy;
        }
        if (hit_brick(g, b->x, y)) b->vy = -b->vy;
        else b->y = y;

        /* the platform; its upper side also saves a ball that is a little late */
        int under = b->y / FX + BR_BALL - BR_PAD_Y, px = b->x / FX;
        if (b->vy > 0 && under > 0 && under <= BR_PAD_H && px + BR_BALL > g->pad_x && px < g->pad_x + g->pad_w) {
            int speed = br_speed(g->stage), half = (g->pad_w + BR_BALL) / 2;
            int off = px + BR_BALL / 2 - (g->pad_x + g->pad_w / 2);
            set_dir(b, speed, max_vx(speed) * off / half, true); /* the place decides the angle */
            b->y = (BR_PAD_Y - BR_BALL) * FX;
            g->events |= BRE_PAD;
            return;
        }
        if (b->y >= BR_H * FX) b->on = false;
    }
}

/* Two copies of a ball that is in play, to its left and right */
static void more_balls(br_t *g)
{
    int speed = br_speed(g->stage), from = 0, turn = speed / 2;
    while (from < BR_BALLS && !g->ball[from].on) from++;
    if (from == BR_BALLS) return;
    const br_ball_t b = g->ball[from];
    for (int i = 0, n = 0; i < BR_BALLS && n < 2; i++) {
        if (g->ball[i].on) continue;
        int32_t vx = b.vx + (n ? -turn : turn), lim = max_vx(speed);
        if (vx > lim) vx = b.vx - 2 * turn;  /* no room on this side */
        if (vx < -lim) vx = b.vx + 2 * turn;
        g->ball[i] = b;
        set_dir(&g->ball[i], speed, vx, b.vy < 0);
        n++;
    }
}

static void move_bonuses(br_t *g)
{
    for (int i = 0; i < BR_BONUSES; i++) {
        br_fall_t *f = &g->fall[i];
        if (!f->type) continue;
        f->y += BR_BONUS_SPEED;
        if (f->y + BR_BONUS_H > BR_PAD_Y && f->y < BR_PAD_Y + BR_PAD_H && f->x + BR_BONUS_W > g->pad_x &&
            f->x < g->pad_x + g->pad_w) {
            if (f->type == BRB_MULTI) more_balls(g);
            else {
                g->wide = BR_WIDE_FRAMES;
                set_width(g, BR_PAD_WIDE);
            }
            f->type = BRB_NONE;
            g->events |= BRE_BONUS;
            add_score(g, 50);
        } else if (f->y >= BR_H) f->type = BRB_NONE;
    }
}

static void play(br_t *g, const br_input_t *in)
{
    if (g->wide && !--g->wide) set_width(g, BR_PAD_W);
    move_pad(g, in);
    for (int i = 0; i < BR_BALLS; i++)
        if (g->ball[i].on) move_ball(g, &g->ball[i]);
    if (!g->left) {
        add_score(g, 100 * g->stage);
        g->timer = CLEAR_FRAMES;
        set_state(g, BRS_CLEAR);
        return;
    }
    move_bonuses(g);
    if (br_balls(g)) return;
    g->events |= BRE_LOST | BRE_HUD;
    if (--g->lives > 0) {
        ready(g);
        return;
    }
    g->timer = OVER_FRAMES;
    set_state(g, BRS_OVER);
}

/* ---------------------------------------------------------------- game */
void br_init(br_t *g, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->seed = seed;
    g->stage = 1;
    g->lives = BR_LIVES;
    g->pad_dir = 1;
    g->pad_w = BR_PAD_W;
}

void br_new(br_t *g)
{
    g->stage = 1;
    g->lives = BR_LIVES;
    g->score = 0;
    set_pad(g, (BR_W - g->pad_w) / 2);
    start_stage(g);
}

void br_pause(br_t *g)
{
    if (g->st == BRS_PLAY) set_state(g, BRS_PAUSED);
}

void br_step(br_t *g, const br_input_t *in)
{
    g->events = 0;
    g->frame++;
    switch (g->st) {
    case BRS_TITLE:
        if (in->go) br_new(g);
        break;
    case BRS_READY:
        move_pad(g, in);
        rest_ball(g);
        if (in->go) {
            int speed = br_speed(g->stage);
            set_dir(&g->ball[0], speed, g->pad_dir * speed / 3, true);
            set_state(g, BRS_PLAY);
        }
        break;
    case BRS_PLAY:
        if (in->pause) br_pause(g);
        else play(g, in);
        break;
    case BRS_PAUSED:
        if (in->go) set_state(g, BRS_PLAY);
        break;
    case BRS_CLEAR:
        if (g->timer) {
            g->timer--;
        } else {
            g->stage++;
            start_stage(g);
        }
        break;
    case BRS_OVER:
        if (g->timer) g->timer--;
        else if (in->go) br_new(g);
        break;
    }
}
