#include "testfw.h"
#include "../src/core/game.h"

static const gm_input_t k_none = {0};

/* Steer to the middle of the gap a little ahead of the ship (perfect input,
 * no AD KEY latency). */
static gm_input_t autopilot(const game_t *g)
{
    gm_input_t in = {0};
    int c0 = GM_SHIP_X / GM_CW, c1 = (GM_SHIP_X + GM_SHIP_W + 20) / GM_CW;
    int cmax = 0, fmin = GM_H;
    for (int c = c0; c <= c1 && c < GM_COLS; c++) {
        if (game_ceil(g, c) > cmax) cmax = game_ceil(g, c);
        if (game_floor(g, c) < fmin) fmin = game_floor(g, c);
    }
    int target = (cmax + fmin) / 2 - GM_SHIP_H / 2;
    in.up = g->ship_y > target + 2;
    in.down = g->ship_y < target - 2;
    return in;
}

static void check_visible_terrain(const game_t *g, int *bad)
{
    int gap = game_min_gap(g->stage), slope = game_max_slope(g->stage);
    for (int c = 0; c < GM_COLS; c++) {
        int ce = game_ceil(g, c), fl = game_floor(g, c);
        if (ce < 0 || fl > GM_H || fl - ce < gap) (*bad)++;
        if (c + 1 < GM_COLS) {
            if (abs(game_ceil(g, c + 1) - ce) > slope) (*bad)++;
            if (abs(game_floor(g, c + 1) - fl) > slope) (*bad)++;
        }
    }
}

static void check_ground_objects(const game_t *g, int *bad)
{
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        const gm_obj_t *o = &g->obj[i];
        bool ground = o->type == GO_JAMMER || (o->type == GO_ROCKET && !o->state);
        if (!ground || o->x < 0 || o->x + o->w > GM_W) continue;
        for (int x = o->x; x < o->x + o->w; x += GM_CW) {
            int col = x / GM_CW;
            if (game_floor(g, col) != o->y + o->h) (*bad)++;      /* sits on flat floor */
            if (game_ceil(g, col) > o->y - 8) (*bad)++;           /* room above */
        }
    }
}

static void test_terrain_invariants(void)
{
    int bad = 0, cleared = 0, runs = 0;
    for (uint32_t seed = 1; seed <= 8; seed++) {
        for (int stage = 1; stage <= 6; stage++) {
            game_t g;
            game_init(&g, seed * 7919u);
            game_new(&g);
            g.stage = stage;
            g.invulnerable = true;
            game_restart_stage(&g);
            runs++;
            for (int f = 0; f < 1600 && g.st == GS_PLAY; f++) {
                game_step(&g, &k_none);
                check_visible_terrain(&g, &bad);
                check_ground_objects(&g, &bad);
            }
            cleared += g.st == GS_CLEAR;
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(cleared, runs); /* every stage ends at its relay */
}

static void test_determinism(void)
{
    game_t a, b, c;
    game_init(&a, 42);
    game_init(&b, 42);
    game_init(&c, 43);
    game_new(&a);
    game_new(&b);
    game_new(&c);
    a.invulnerable = b.invulnerable = c.invulnerable = true;
    int diff_ab = 0, diff_ac = 0;
    for (int f = 0; f < 400; f++) {
        game_step(&a, &k_none);
        game_step(&b, &k_none);
        game_step(&c, &k_none);
        for (int col = 0; col < GM_COLS; col++) {
            diff_ab += game_floor(&a, col) != game_floor(&b, col);
            diff_ac += game_floor(&a, col) != game_floor(&c, col);
        }
    }
    CHECK_EQ_INT(diff_ab, 0);
    CHECK(memcmp(a.obj, b.obj, sizeof(a.obj)) == 0);
    CHECK(diff_ac > 0);

    /* restarting a stage regenerates exactly the same cavern */
    game_t d;
    game_init(&d, 99);
    game_new(&d);
    uint16_t first[GM_COLS];
    for (int col = 0; col < GM_COLS; col++) first[col] = (uint16_t)game_floor(&d, col);
    d.invulnerable = true;
    for (int f = 0; f < 300; f++) game_step(&d, &k_none);
    game_restart_stage(&d);
    int same = 0;
    for (int col = 0; col < GM_COLS; col++) same += first[col] == game_floor(&d, col);
    CHECK_EQ_INT(same, GM_COLS);
}

static void test_autopilot_clears_terrain(void)
{
    /* perfect steering through 5 stages without enemies never crashes:
     * terrain is always passable at ship speed */
    for (uint32_t seed = 1; seed <= 3; seed++) {
        game_t g;
        game_init(&g, seed * 104729u);
        g.enemies = false;
        game_new(&g);
        int crashes = 0;
        for (int f = 0; f < 20000 && g.stage <= 5; f++) {
            gm_input_t in = autopilot(&g);
            game_step(&g, &in);
            crashes += (g.events & GE_CRASH) != 0;
        }
        CHECK_EQ_INT(crashes, 0);
        CHECK(g.stage > 5);
        CHECK_EQ_INT(g.lives, GM_LIVES);
        CHECK(g.score >= 1000u + 2000u + 3000u + 4000u + 5000u);
    }
}

static void test_crash_lives_and_game_over(void)
{
    game_t g;
    game_init(&g, 5);
    game_new(&g);
    gm_input_t down = {.down = true};
    int f = 0;
    while (g.st == GS_PLAY && f++ < 200) game_step(&g, &down);
    CHECK_EQ_INT(g.st, GS_DYING);
    int scroll = g.scroll;
    for (int i = 0; i < 10; i++) game_step(&g, &down);
    CHECK_EQ_INT(g.scroll, scroll); /* world frozen while the ship explodes */
    while (g.st == GS_DYING) game_step(&g, &k_none);
    CHECK_EQ_INT(g.lives, GM_LIVES - 1);
    CHECK_EQ_INT(g.st, GS_PLAY);
    CHECK_EQ_INT(g.scroll, 0); /* stage restarted */
    g.score = 1234;
    for (int life = 0; life < GM_LIVES - 1; life++) {
        f = 0;
        while (g.st == GS_PLAY && f++ < 200) game_step(&g, &down);
        while (g.st == GS_DYING) game_step(&g, &k_none);
    }
    CHECK_EQ_INT(g.st, GS_OVER);
    CHECK_EQ_INT(g.hi, 1234);
    gm_input_t start = {.start = true};
    game_step(&g, &start);
    CHECK_EQ_INT(g.st, GS_OVER); /* keys ignored right after game over */
    for (int i = 0; i < 30; i++) game_step(&g, &k_none);
    game_step(&g, &start);
    CHECK_EQ_INT(g.st, GS_TITLE);
    game_step(&g, &start);
    CHECK_EQ_INT(g.st, GS_PLAY);
    CHECK_EQ_INT(g.score, 0);
    CHECK_EQ_INT(g.hi, 1234);
}

static void test_shot_destroys_jammer(void)
{
    game_t g;
    game_init(&g, 7);
    g.enemies = false;
    game_new(&g);
    g.ship_y = GM_START_FLOOR - 20 - 7; /* laser row inside the tower */
    /* inside the flat start zone (first 36 columns, floor GM_START_FLOOR) */
    int i = game_spawn(&g, GO_JAMMER, 100, GM_START_FLOOR - 20);
    CHECK(i >= 0);
    for (int f = 0; f < 30 && g.kills == 0; f++) game_step(&g, &k_none); /* autofire */
    CHECK_EQ_INT(g.kills, 1);
    CHECK_EQ_INT(g.score, 100);
    CHECK_EQ_INT(game_count(&g, GO_JAMMER), 0);
    CHECK(game_count(&g, GO_BOOM) >= 1);
}

static void test_bomb_destroys_ground_target(void)
{
    game_t g;
    game_init(&g, 8);
    g.enemies = false;
    g.autofire = false;
    game_new(&g);
    g.ship_y = 150;
    game_spawn(&g, GO_JAMMER, 104, GM_START_FLOOR - 20); /* meets the falling bomb */
    gm_input_t bomb = {.bomb_press = true};
    game_step(&g, &bomb);
    CHECK_EQ_INT(game_count(&g, GO_BOMB), 1);
    for (int f = 0; f < 25 && g.kills == 0; f++) game_step(&g, &k_none);
    CHECK_EQ_INT(g.kills, 1);
    CHECK_EQ_INT(g.score, 100);
    CHECK_EQ_INT(game_count(&g, GO_SHOT), 0); /* autofire off */
}

static void test_rocket_launch_and_ship_hit(void)
{
    game_t g;
    game_init(&g, 9);
    g.enemies = false;
    g.autofire = false;
    game_new(&g);
    int i = game_spawn(&g, GO_ROCKET, 300, GM_START_FLOOR - 24);
    g.obj[i].aux = 150;
    int y0 = g.obj[i].y, launched_at = -1;
    for (int f = 0; f < 60 && g.st == GS_PLAY; f++) {
        game_step(&g, &k_none);
        if (launched_at < 0 && g.obj[i].state) launched_at = g.obj[i].x;
    }
    CHECK(launched_at >= 0);
    CHECK(launched_at - GM_SHIP_X < 150);
    CHECK(launched_at - GM_SHIP_X >= 150 - GM_CW);
    CHECK(g.obj[i].type != GO_ROCKET || g.obj[i].y < y0); /* rose (or left) */

    /* a rocket rising through the ship's path destroys the ship */
    game_t h;
    game_init(&h, 10);
    h.enemies = false;
    h.autofire = false;
    game_new(&h);
    h.ship_y = 120;
    int r = game_spawn(&h, GO_ROCKET, 60, 160); /* reaches the ship row after 4 frames */
    h.obj[r].state = 1;
    h.obj[r].vy = -8;
    for (int f = 0; f < 20 && h.st == GS_PLAY; f++) game_step(&h, &k_none);
    CHECK_EQ_INT(h.st, GS_DYING);
}

static void test_drone_stays_in_gap(void)
{
    game_t g;
    game_init(&g, 11);
    g.enemies = false;
    g.invulnerable = true;
    g.autofire = false;
    game_new(&g);
    int i = game_spawn(&g, GO_DRONE, 400, 100);
    g.obj[i].vy = 2;
    int bad = 0, moved = 0, y_prev = g.obj[i].y;
    for (int f = 0; f < 90 && g.obj[i].type == GO_DRONE; f++) {
        game_step(&g, &k_none);
        const gm_obj_t *o = &g.obj[i];
        if (o->type != GO_DRONE || o->x < 0) break;
        int col = (o->x + o->w / 2) / GM_CW;
        if (col >= GM_COLS) continue;
        if (o->y < game_ceil(&g, col) || o->y + o->h > game_floor(&g, col)) bad++;
        moved += o->y != y_prev;
        y_prev = o->y;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK(moved > 10);
}

static void test_pause(void)
{
    game_t g;
    game_init(&g, 12);
    game_new(&g);
    for (int f = 0; f < 5; f++) game_step(&g, &k_none);
    int32_t s = g.scroll;
    gm_input_t p = {.pause = true};
    game_step(&g, &p);
    CHECK_EQ_INT(g.st, GS_PAUSED);
    for (int f = 0; f < 20; f++) game_step(&g, &k_none);
    CHECK_EQ_INT(g.scroll, s);
    game_step(&g, &p);
    CHECK_EQ_INT(g.st, GS_PLAY);
    CHECK(g.events & GE_RESET); /* page redraws after the overlay */
    game_step(&g, &k_none);
    CHECK_EQ_INT(g.scroll, s + 1);
}

static void test_object_pool_bounded(void)
{
    game_t g;
    game_init(&g, 13);
    g.invulnerable = true;
    game_new(&g);
    g.stage = 6; /* most enemies */
    game_restart_stage(&g);
    gm_input_t in = {.bomb = true};
    int max_used = 0;
    for (int f = 0; f < 1500 && g.st == GS_PLAY; f++) {
        game_step(&g, &in);
        int used = 0;
        for (int i = 0; i < GM_MAX_OBJ; i++) used += g.obj[i].type != GO_NONE;
        if (used > max_used) max_used = used;
        CHECK(game_count(&g, GO_SHOT) <= 4);
        CHECK(game_count(&g, GO_BOMB) <= 2);
    }
    CHECK(max_used <= GM_MAX_OBJ);
    CHECK(g.kills > 0);
}

void suite_game(void)
{
    printf("[game]\n");
    RUN(test_terrain_invariants);
    RUN(test_determinism);
    RUN(test_autopilot_clears_terrain);
    RUN(test_crash_lives_and_game_over);
    RUN(test_shot_destroys_jammer);
    RUN(test_bomb_destroys_ground_target);
    RUN(test_rocket_launch_and_ship_hit);
    RUN(test_drone_stays_in_gap);
    RUN(test_pause);
    RUN(test_object_pool_bounded);
}
