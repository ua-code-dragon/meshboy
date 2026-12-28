/* Brick breaker: stages, bounces, bonuses, lives, whole games by a simple player */
#include <string.h>
#include "../../crowpanel_diag/tests/testfw.h"
#include "core/bricks.h"

static uint32_t s_rng = 777;
static uint32_t rnd(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
#define V1 (9 * 128) /* speed of the ball in stage 1 */
static const br_input_t IDLE = {.target = -1}, GO = {.target = -1, .go = true}, PAUSE = {.target = -1, .pause = true};

static int bricks(const br_t *g)
{
    int n = 0;
    for (int r = 0; r < BR_ROWS; r++)
        for (int c = 0; c < BR_COLS; c++) n += g->row[r] >> c & 1;
    return n;
}

static bool in_brick(const br_t *g, const br_ball_t *b)
{
    int x = b->x / 256, y = b->y / 256;
    for (int r = 0; r < BR_ROWS; r++)
        for (int c = 0; c < BR_COLS; c++)
            if ((g->row[r] >> c & 1) && x < (c + 1) * BR_CW && x + BR_BALL > c * BR_CW &&
                y < BR_TOP + (r + 1) * BR_CH && y + BR_BALL > BR_TOP + r * BR_CH) return true;
    return false;
}

/* true for every state a game may be in between two frames */
static bool sound_state(const br_t *g)
{
    if (g->left != bricks(g) || g->pad_x < 0 || g->pad_x + g->pad_w > BR_W) return false;
    if (g->pad_w != (g->wide ? BR_PAD_WIDE : BR_PAD_W) || g->hi < g->score) return false;
    if (g->lives < 0 || g->lives > BR_LIVES || (g->st == BRS_PLAY && !br_balls(g))) return false;
    int s = br_speed(g->stage);
    for (int i = 0; i < BR_BALLS; i++) {
        const br_ball_t *b = &g->ball[i];
        if (!b->on) continue;
        if (b->x < 0 || b->x > (BR_W - BR_BALL) * 256 || b->y < 0 || b->y >= BR_H * 256 || in_brick(g, b)) return false;
        if (g->st != BRS_PLAY) continue;
        double v = (double)b->vx * b->vx + (double)b->vy * b->vy;
        if (v > (double)s * s || v < (double)(s - 2) * (s - 2)) return false; /* always the same speed */
        if (b->vy * 9 / 4 < s && -b->vy * 9 / 4 < s) return false;            /* never flatter than 60 degrees */
    }
    return true;
}

static void stages(void)
{
    uint16_t a[BR_ROWS], b[BR_ROWS];
    int same = 0, bonus[3] = {0}, all = 0, last = 0;
    bool ok = true;
    for (uint32_t seed = 1; seed <= 300; seed++)
        for (int stage = 1; stage <= 30; stage++) {
            int n = br_level(seed, stage, a), rows = 0;
            ok &= n == br_level(seed, stage, b) && !memcmp(a, b, sizeof(a)); /* the seed decides */
            for (int r = 0; r < BR_ROWS; r++) {
                if (a[r]) rows = r + 1;
                for (int c = 0; c < BR_COLS; c++) {
                    ok &= (a[r] >> c & 1) == (a[r] >> (BR_COLS - 1 - c) & 1);
                    bonus[br_bonus_at(seed, stage, r, c)]++;
                    all++;
                }
                ok &= !(a[r] >> BR_COLS);
            }
            ok &= n >= 21 && n <= BR_ROWS * BR_COLS && rows <= 3 + (stage - 1) / 2 + 1;
            if (stage == 1) ok &= n <= 4 * BR_COLS;
            br_level(seed + 1, stage, b);
            same += !memcmp(a, b, sizeof(a));
            br_level(seed, stage + 1, b);
            same += !memcmp(a, b, sizeof(a));
        }
    CHECK(ok);
    CHECK(same < 20);
    CHECK(bonus[BRB_MULTI] > all / 12 && bonus[BRB_MULTI] < all / 8);
    CHECK(bonus[BRB_WIDE] > all / 12 && bonus[BRB_WIDE] < all / 8);
    for (int s = 1; s < 100; s++) {
        CHECK(br_speed(s) >= last && br_speed(s) <= 7 * 256);
        last = br_speed(s);
    }
    CHECK(br_speed(1) == V1 && last == 7 * 256);
}

/* one ball in an empty field, except for one far brick, so that the stage goes on */
static void field(br_t *g)
{
    br_init(g, 5);
    br_new(g);
    br_step(g, &GO);
    memset(g->row, 0, sizeof(g->row));
    g->row[0] = 1u << 11;
    g->left = 1;
}

static void place(br_t *g, int x, int y, int vx, int vy)
{
    g->ball[0] = (br_ball_t){true, x * 256, y * 256, vx, vy};
}

static void states(void)
{
    br_t g;
    br_init(&g, 9);
    CHECK(g.st == BRS_TITLE && g.hi == 0);
    br_step(&g, &IDLE);
    CHECK(g.st == BRS_TITLE && !g.events);
    br_step(&g, &GO);
    CHECK(g.st == BRS_READY && g.stage == 1 && g.lives == BR_LIVES && (g.events & BRE_RESET) && (g.events & BRE_STATE));
    CHECK(g.left == bricks(&g) && br_balls(&g) == 1);
    /* the ball goes with the platform until it is launched */
    br_input_t left = {.dir = -1, .target = -1};
    for (int i = 0; i < 200; i++) br_step(&g, &left);
    CHECK(g.pad_x == 0 && g.ball[0].x == (BR_PAD_W - BR_BALL) / 2 * 256 && g.st == BRS_READY);
    br_input_t finger = {.target = BR_W + 50};
    br_step(&g, &finger);
    CHECK(g.pad_x == BR_PAD_DRAG);
    for (int i = 0; i < 40; i++) br_step(&g, &finger);
    CHECK(g.pad_x == BR_W - BR_PAD_W);
    finger.target = 240;
    for (int i = 0; i < 40; i++) br_step(&g, &finger);
    CHECK(g.pad_x + BR_PAD_W / 2 == 240);
    br_step(&g, &PAUSE);
    CHECK(g.st == BRS_READY);
    br_step(&g, &GO);
    CHECK(g.st == BRS_PLAY && g.ball[0].vx < 0 && g.ball[0].vy < 0); /* to the side the platform moved */
    br_step(&g, &IDLE);
    br_step(&g, &GO);
    CHECK(g.st == BRS_PLAY);
    br_step(&g, &PAUSE);
    CHECK(g.st == BRS_PAUSED && g.events == BRE_STATE);
    br_t was = g;
    for (int i = 0; i < 100; i++) br_step(&g, &left);
    CHECK(!memcmp(g.ball, was.ball, sizeof(g.ball)) && g.pad_x == was.pad_x);
    br_step(&g, &GO);
    CHECK(g.st == BRS_PLAY);
    br_pause(&g);
    CHECK(g.st == BRS_PAUSED);
    br_pause(&g);
    br_step(&g, &GO);
    /* three balls down, then the next game keeps the high score */
    for (int life = BR_LIVES; life > 0; life--) {
        CHECK(g.lives == life && g.st == BRS_PLAY);
        g.score = g.hi = 120;
        place(&g, 0, 280, 0, 600);
        g.pad_x = 300;
        for (int i = 0; i < 10 && g.st == BRS_PLAY; i++) br_step(&g, &IDLE);
        CHECK((g.events & BRE_LOST) && g.lives == life - 1 && g.st == (life > 1 ? BRS_READY : BRS_OVER));
        if (life > 1) br_step(&g, &GO);
    }
    br_step(&g, &GO);
    CHECK(g.st == BRS_OVER); /* a key still held does nothing yet */
    for (int i = 0; i < 100; i++) br_step(&g, &IDLE);
    CHECK(g.st == BRS_OVER);
    br_step(&g, &GO);
    CHECK(g.st == BRS_READY && g.score == 0 && g.hi == 120 && g.lives == BR_LIVES && g.stage == 1);
}

static void bounces(void)
{
    br_t g;
    field(&g);
    place(&g, 2, 200, -500, -400);
    br_step(&g, &IDLE);
    br_step(&g, &IDLE);
    CHECK(g.ball[0].vx == 500 && g.ball[0].vy == -400);
    place(&g, BR_W - BR_BALL - 1, 200, 500, -400);
    br_step(&g, &IDLE);
    CHECK(g.ball[0].vx == -500);
    place(&g, 100, 1, 0, -V1);
    br_step(&g, &IDLE);
    CHECK(g.ball[0].vy == V1 && g.ball[0].y >= 0);

    /* the place on the platform decides the angle, the speed stays */
    int last = -10000;
    for (int x = 200 - BR_BALL + 1; x < 200 + BR_PAD_W; x++) {
        g.pad_x = 200;
        place(&g, x, BR_PAD_Y - BR_BALL - 1, 0, V1);
        br_step(&g, &IDLE);
        CHECK((g.events & BRE_PAD) && g.ball[0].vy < 0 && g.ball[0].vx >= last && sound_state(&g));
        last = g.ball[0].vx;
        if (x == 200 + (BR_PAD_W - BR_BALL) / 2) CHECK(g.ball[0].vx == 0);
        if (x == 200) CHECK(g.ball[0].vx < 0);
    }
    CHECK(last > 400);
    /* beside the platform it falls, and coming from below nothing happens */
    place(&g, 200 + BR_PAD_W, BR_PAD_Y - BR_BALL - 1, 0, V1);
    br_step(&g, &IDLE);
    CHECK(!(g.events & BRE_PAD) && g.ball[0].vy > 0);

    /* a brick from below, from the side, and two at once */
    field(&g);
    g.row[2] = 1u << 5;
    g.left = 2;
    int y = BR_TOP + 2 * BR_CH, x = 5 * BR_CW;
    place(&g, x + 10, y + BR_CH + 1, 0, -V1);
    br_step(&g, &IDLE);
    CHECK((g.events & BRE_BRICK) && g.left == 1 && !g.row[2] && g.ball[0].vy == V1 && g.score == 10);
    g.row[2] = 1u << 5;
    g.left = 2;
    place(&g, x - BR_BALL, y + 4, 500, -400);
    br_step(&g, &IDLE);
    CHECK(g.left == 1 && g.ball[0].vx == -500 && g.ball[0].vy == -400);
    g.row[2] = 3u << 5;
    g.left = 3;
    place(&g, x + BR_CW - 3, y + BR_CH + 1, 0, -V1); /* 3 px on the left one, 5 on the right one */
    br_step(&g, &IDLE);
    CHECK(g.left == 2 && g.row[2] == 1u << 5 && g.ball[0].vy == V1);
}

static void catch_bonus(br_t *g, br_bonus_t t)
{
    g->fall[0] = (br_fall_t){(uint8_t)t, (int16_t)(g->pad_x + 10), BR_PAD_Y - BR_BONUS_H};
    br_step(g, &IDLE);
}

static void bonuses(void)
{
    br_t g;
    field(&g);
    /* balls: 1, 3, 5, 6, 6; every copy goes its own way */
    static const int k_n[] = {3, 5, 6, 6};
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < BR_BALLS; k++) if (g.ball[k].on) g.ball[k].y = 200 * 256;
        catch_bonus(&g, BRB_MULTI);
        CHECK((g.events & BRE_BONUS) && br_balls(&g) == k_n[i] && sound_state(&g) && !g.fall[0].type);
    }
    CHECK(g.score == 200);
    int lim = V1 * 222 / 256;
    for (int vx = -lim; vx <= lim; vx += lim / 4)
        for (int up = 0; up < 2; up++) {
            field(&g);
            int vy = 0;
            while (vx * vx + vy * vy < V1 * V1) vy++;
            place(&g, 200, 200, vx, up ? 1 - vy : vy - 1);
            catch_bonus(&g, BRB_MULTI);
            const br_ball_t *b = g.ball;
            CHECK(br_balls(&g) == 3 && b[0].vx != b[1].vx && b[0].vx != b[2].vx && b[1].vx != b[2].vx && sound_state(&g));
            CHECK((b[1].vy < 0) == up && (b[2].vy < 0) == up);
        }
    /* one of several balls may be lost */
    field(&g);
    place(&g, 100, 100, 0, V1);
    g.ball[3] = (br_ball_t){true, 0, 286 * 256, 0, V1};
    g.pad_x = 300;
    br_step(&g, &IDLE);
    br_step(&g, &IDLE);
    CHECK(br_balls(&g) == 1 && g.lives == BR_LIVES && g.st == BRS_PLAY);

    /* wide: around the same middle, inside the field, for 15 s from the last one */
    field(&g);
    g.pad_x = 200;
    place(&g, 0, 100, 0, -V1);
    catch_bonus(&g, BRB_WIDE);
    CHECK(g.pad_w == BR_PAD_WIDE && g.pad_x == 200 - (BR_PAD_WIDE - BR_PAD_W) / 2 && g.wide == BR_WIDE_FRAMES);
    for (int i = 0; i < BR_WIDE_FRAMES - 1; i++) {
        place(&g, 0, 100, 0, -V1);
        br_step(&g, &IDLE);
    }
    CHECK(g.pad_w == BR_PAD_WIDE && g.wide == 1);
    catch_bonus(&g, BRB_WIDE);
    CHECK(g.pad_w == BR_PAD_WIDE && g.wide == BR_WIDE_FRAMES);
    for (int i = 0; i < BR_WIDE_FRAMES; i++) {
        place(&g, 0, 100, 0, -V1);
        br_step(&g, &IDLE);
    }
    CHECK(g.pad_w == BR_PAD_W && g.pad_x == 200 && !g.wide);
    g.pad_x = 0;
    catch_bonus(&g, BRB_WIDE);
    CHECK(g.pad_x == 0 && sound_state(&g));
    /* it ends with the life, and a bonus that is not caught does nothing */
    g.fall[1] = (br_fall_t){BRB_MULTI, 440, 200};
    place(&g, 470, 287, 0, V1);
    br_step(&g, &IDLE);
    CHECK(g.st == BRS_READY && g.pad_w == BR_PAD_W && !g.wide && !g.fall[1].type);
    field(&g);
    g.fall[0] = (br_fall_t){BRB_MULTI, 0, 200};
    g.pad_x = 300;
    for (int i = 0; i < 60; i++) {
        place(&g, 100, 100, 0, -V1);
        br_step(&g, &IDLE);
    }
    CHECK(!g.fall[0].type && br_balls(&g) == 1 && g.score == 0);

    /* bricks drop what br_bonus_at() says */
    int seen[3] = {0};
    for (int stage = 1; stage < 12; stage++)
        for (int c = 0; c < BR_COLS - 1; c++) {
            field(&g);
            g.stage = stage;
            g.row[0] |= (uint16_t)(1u << c);
            g.left = 2;
            place(&g, c * BR_CW + 16, BR_TOP + BR_CH, 0, -br_speed(stage));
            br_step(&g, &IDLE);
            br_bonus_t t = br_bonus_at(g.seed, stage, 0, c);
            CHECK(g.left == 1 && g.fall[0].type == t);
            seen[t]++;
        }
    CHECK(seen[BRB_NONE] && seen[BRB_MULTI] && seen[BRB_WIDE]);
}

/* A player who follows the lowest ball that comes down and hits it off centre,
 * a little differently every time. keys: only with LEFT and RIGHT. */
static br_input_t player(const br_t *g, bool keys)
{
    static int off;
    const br_ball_t *b = NULL;
    br_input_t in = {.target = -1};
    if (g->st != BRS_PLAY) {
        in.go = true;
        return in;
    }
    if (g->events & BRE_PAD) off = (int)(rnd() % 41u) - 20;
    for (int i = 0; i < BR_BALLS; i++)
        if (g->ball[i].on && (!b || (g->ball[i].vy > 0 && (b->vy < 0 || g->ball[i].y > b->y)))) b = &g->ball[i];
    int x = b->x / 256 + BR_BALL / 2;
    if (b->vy > 0) { /* where it will come down */
        x += (int)((int64_t)b->vx * (BR_PAD_Y - BR_BALL - b->y / 256) / b->vy);
        while (x < 0 || x > BR_W) x = x < 0 ? -x : 2 * BR_W - x;
    }
    x += off;
    if (!keys) in.target = (int16_t)(x < 0 ? 0 : x);
    else if (x > g->pad_x + g->pad_w / 2 + 4) in.dir = 1;
    else if (x < g->pad_x + g->pad_w / 2 - 4) in.dir = -1;
    return in;
}

static void whole_games(void)
{
    int longest = 0, lost = 0, cleared = 0, caught = 0, most = 0;
    for (int game = 0; game < 40; game++) {
        br_t g;
        br_init(&g, rnd());
        bool keys = game & 1, ok = true;
        int since = 0;
        for (int stage = 0; stage < 20;) {
            br_input_t in = player(&g, keys);
            int left = g.left;
            br_step(&g, &in);
            ok &= sound_state(&g) && (g.left <= left || (g.events & BRE_RESET));
            since++;
            if (g.events & BRE_LOST) {
                lost++;
                if (g.st == BRS_READY) g.lives = BR_LIVES; /* this is about the bricks, not the skill */
            }
            if (g.events & BRE_BONUS) caught++;
            if (br_balls(&g) > most) most = br_balls(&g);
            if (g.st == BRS_CLEAR && (g.events & BRE_STATE)) {
                if (since > longest) longest = since;
                since = 0;
                stage++;
                cleared++;
            }
            if (g.st == BRS_OVER || since > 100000) break;
        }
        CHECK(ok);
        CHECK(g.stage >= 20 && g.st == BRS_CLEAR);
    }
    CHECK(most == BR_BALLS && caught > 1000);
    printf("  %d stages cleared, longest %d s, %d balls lost, %d bonuses caught\n", cleared,
           longest * BR_FRAME_MS / 1000, lost, caught);
}

/* The same seed and the same keys give the same game: scores can be compared */
static void repeatable(void)
{
    br_t a, b;
    br_init(&a, 31337);
    br_init(&b, 31337);
    for (int i = 0; i < 20000; i++) {
        br_input_t in = {.dir = (int8_t)((int)(rnd() % 3u) - 1), .target = -1, .go = rnd() % 50u == 0, .pause = rnd() % 500u == 0};
        br_step(&a, &in);
        br_step(&b, &in);
        if (!sound_state(&a)) break;
    }
    CHECK(sound_state(&a) && a.frame == 20000 && a.score == b.score && a.stage == b.stage &&
          !memcmp(a.row, b.row, sizeof(a.row)) && a.hi > 0);
}

void suite_bricks(void)
{
    RUN(stages);
    RUN(states);
    RUN(bounces);
    RUN(bonuses);
    RUN(whole_games);
    RUN(repeatable);
}
