/* paired checkers: invitation to result, with losses, repeats and restarts */
#include "unit.h"

static bool ready3(void)
{
    return mtc_ready(&unit(0)->c.mt) && mtc_ready(&unit(1)->c.mt) &&
           (!unit(2)->radio.node || mtc_ready(&unit(2)->c.mt));
}
static bool invited1(void) { return gp_invites(&unit(1)->gp) > 0; }
static bool choosing1(void) { return unit(1)->gp.st == GP_CHOOSING; }
static bool playing(void) { return unit(0)->gp.st == GP_PLAYING && unit(1)->gp.st == GP_PLAYING; }
static uint32_t s_rng = 77;
static uint32_t rnd(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }

static void to_playing(int colour)
{
    unit_t *a = unit(0), *b = unit(1);
    CHECK(gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now));
    CHECK(run_until(invited1, 200000));
    CHECK(gp_accept(&b->gp, 0, g_now));
    CHECK(run_until(choosing1, 200000));
    CHECK(gp_start(&b->gp, (uint8_t)colour, g_now));
    CHECK(run_until(playing, 200000));
}

static bool my_turn(int i)
{
    unit_t *u = unit(i);
    return u->gp.st == GP_PLAYING && !u->gp.move_open && u->ck.g.result == CK_ONGOING &&
           u->ck.g.b.side == u->ck.my_colour;
}

static void move_random(int i)
{
    static ck_list_t l;
    unit_t *u = unit(i);
    ck_moves(&u->ck.g.b, &l);
    ck_move_t m = l.m[rnd() % (unsigned)l.n];
    CHECK(ckpair_play(&u->ck, &u->gp, &m, g_now));
}

static void whole_game(int loss, int dup, uint32_t seed, bool restarts)
{
    unit_reset(2, loss, dup, seed);
    run_until(ready3, 5000);
    to_playing((int)(seed & 1));
    unit_t *a = unit(0), *b = unit(1);
    CHECK(b->ck.my_colour == (seed & 1) && a->ck.my_colour != b->ck.my_colour);
    CHECK(b->ck.g.b.side == b->ck.my_colour); /* the guest goes first */
    uint32_t t0 = g_now;
    int moves = 0, restarted = 0;
    while ((a->gp.st != GP_OVER || b->gp.st != GP_OVER) && g_now - t0 < 40000000u) {
        for (int i = 0; i < 2; i++)
            if (my_turn(i)) { move_random(i); moves++; }
        if (restarts && moves >= 10 * (restarted + 1) && restarted < 4) {
            /* one device loses everything in the middle of the game */
            int i = restarted++ & 1;
            unit_restart(i);
        }
        /* the player whose opponent is silent presses SYNC */
        for (int i = 0; i < 2; i++)
            if (restarts && unit(i)->gp.st == GP_PLAYING && rnd() % 600 == 0) gp_sync(&unit(i)->gp);
        run_ms(200);
    }
    CHECK(a->gp.st == GP_OVER && b->gp.st == GP_OVER);
    CHECK(a->gp.reason == MBR_FINISHED && b->gp.reason == MBR_FINISHED);
    CHECK(a->ck.g.result != CK_ONGOING && a->ck.g.result == b->ck.g.result);
    CHECK(!memcmp(&a->ck.g.b, &b->ck.g.b, sizeof(ck_board_t)));
    printf("  loss %d%%, repeats %d%%%s: %d moves, %s, %u packets, %.1f h on LoRa timing\n", loss, dup,
           restarts ? ", restarts" : "", moves, ck_result_name(a->ck.g.result), g_air.sent,
           (g_now - t0) / 3600000.0);
}

static void games(void)
{
    whole_game(0, 0, 20, false);
    whole_game(0, 0, 21, false);
    whole_game(15, 20, 22, false);
    whole_game(25, 30, 23, false);
    whole_game(0, 0, 24, true);
    whole_game(10, 20, 25, true);
}

/* plays until both have made `more` further moves; nobody presses SYNC */
static bool plays_on(int more, uint32_t max_ms)
{
    int a = unit(0)->gp.ply, b = unit(1)->gp.ply, want = (a > b ? a : b) + more;
    for (uint32_t t = 0; t < max_ms; t += 200) {
        for (int i = 0; i < 2; i++)
            if (my_turn(i)) move_random(i);
        if (unit(0)->gp.ply >= want && unit(1)->gp.ply >= want) return true;
        run_ms(200);
    }
    return false;
}
static bool state_in_flight1(void) { return unit(1)->gp.tx && unit(1)->gp.tx_type == MBP_GAME_STATE; }

/* Found on the bench: one device restarts, the other presses SYNC and makes its
 * move while the position is still on its way. The move must not get lost. */
static void move_during_recovery(void)
{
    unit_reset(2, 0, 0, 50);
    run_until(ready3, 5000);
    to_playing(CK_WHITE);
    CHECK(plays_on(6, 300000));
    while (!my_turn(1)) { if (my_turn(0)) move_random(0); run_ms(200); }
    unit_restart(0);
    run_until(ready3, 10000);
    CHECK(gp_sync(&unit(1)->gp));
    CHECK(run_until(state_in_flight1, 60000) && my_turn(1));
    move_random(1);
    CHECK(plays_on(4, 120000));
    run_ms(20000);
    CHECK(!memcmp(&unit(0)->ck.g.b, &unit(1)->ck.g.b, sizeof(ck_board_t)));
}

/* Whatever made one device fall a move behind: SYNC on either one repairs it */
static void sync_repairs(void)
{
    for (int who = 0; who < 2; who++) {
        unit_reset(2, 0, 0, 51);
        run_until(ready3, 5000);
        to_playing(CK_WHITE);
        CHECK(plays_on(6, 300000));
        while (!my_turn(1)) { if (my_turn(0)) move_random(0); run_ms(200); }
        move_random(1);
        unit(1)->gp.move_open = false; /* pretend that the move had arrived */
        run_ms(60000);
        CHECK(unit(0)->gp.ply + 1 == unit(1)->gp.ply);
        CHECK(gp_sync(&unit(who)->gp));
        CHECK(plays_on(4, 120000));
    }
}

static bool seated0(void) { return unit(0)->gp.st == GP_WAIT_START; }
static bool settled(void) { return !comm_queued(&unit(0)->c) && !comm_queued(&unit(1)->c) && !comm_queued(&unit(2)->c); }

static void broadcast_invitation(void)
{
    unit_reset(3, 0, 0, 30);
    run_until(ready3, 8000);
    unit_t *a = unit(0), *b = unit(1), *c = unit(2);
    CHECK(gp_invite(&a->gp, MTC_BROADCAST, MBG_CHECKERS100, g_now));
    run_ms(8000);
    CHECK(gp_invites(&b->gp) == 1 && gp_invites(&c->gp) == 1 && a->gp.st == GP_INVITING);
    CHECK(gp_accept(&b->gp, 0, g_now) && gp_accept(&c->gp, 0, g_now)); /* both at once */
    run_until(seated0, 60000);
    run_until(settled, 120000);
    unit_t *win = a->gp.peer == NODE[1] ? b : c, *late = win == b ? c : b;
    CHECK(win->gp.st == GP_CHOOSING && late->gp.st == GP_OVER && late->gp.reason == MBR_TAKEN);
    CHECK(gp_start(&win->gp, CK_BLACK, g_now));
    run_ms(20000);
    CHECK(a->gp.st == GP_PLAYING && a->ck.my_colour == CK_WHITE && a->ck.g.b.side == CK_BLACK);
    /* leaving tells the other side, and the game does not come back */
    uint16_t session = a->gp.session;
    gp_leave(&a->gp, MBR_RESIGN, g_now);
    run_ms(60000);
    CHECK(win->gp.st == GP_OVER && win->gp.reason == MBR_RESIGN && win->gp.by_peer);
    CHECK(a->gp.dead_session == session);
    gp_leave(&a->gp, 0, g_now);
    CHECK(a->gp.st == GP_IDLE);
}

static void refusals(void)
{
    unit_reset(2, 0, 0, 31);
    run_until(ready3, 5000);
    unit_t *a = unit(0), *b = unit(1);
    gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now);
    CHECK(!gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now)); /* one at a time */
    run_until(invited1, 60000);
    gp_decline(&b->gp, 0, g_now);
    run_ms(30000);
    CHECK(a->gp.st == GP_OVER && a->gp.reason == MBR_DECLINED && gp_invites(&b->gp) == 0);
    /* withdrawn while the other side still looks at it */
    gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now);
    run_until(invited1, 60000);
    gp_leave(&a->gp, MBR_CANCELLED, g_now);
    run_ms(30000);
    CHECK(gp_invites(&b->gp) == 0 && b->gp.st == GP_IDLE);
    /* nobody answers: ends by itself on both sides */
    gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now);
    run_ms(GP_INVITE_MS + 30000);
    CHECK(a->gp.st == GP_OVER && a->gp.reason == MBR_TIMEOUT && gp_invites(&b->gp) == 0);
    /* accepted but the host has gone: no endless waiting */
    gp_invite(&a->gp, NODE[1], MBG_CHECKERS100, g_now);
    run_until(invited1, 60000);
    unit_restart(0);
    gp_accept(&b->gp, 0, g_now);
    run_ms(200000);
    CHECK(b->gp.st == GP_OVER && b->gp.reason == MBR_CANCELLED);
    /* an unknown game is refused */
    uint8_t inv[4] = {1, 0, 99, 1};
    comm_send(&a->c, NODE[1], MBP_GAME_INVITE, inv, 4, g_now);
    run_ms(30000);
    CHECK(gp_invites(&b->gp) == 0);
}

static void tampering(void)
{
    unit_reset(2, 0, 0, 32);
    run_until(ready3, 5000);
    to_playing(CK_WHITE);
    unit_t *a = unit(0), *b = unit(1);
    ck_game_t before = a->ck.g;
    uint8_t bad[4 + 7] = {0};
    wr16(bad, a->gp.session);
    wr16(bad + 2, 1);
    bad[4] = 40; bad[5] = 10; /* not a legal move */
    comm_send(&b->c, NODE[0], MBP_GAME_MOVE, bad, sizeof(bad), g_now);
    run_ms(60000);
    CHECK(!memcmp(&before.b, &a->ck.g.b, sizeof(before.b)) && a->gp.st == GP_PLAYING);
    /* the boards differ: the next real move repairs them */
    b->ck.g.b.sq[25] = CK_WK;
    move_random(1);
    run_ms(120000);
    CHECK(!memcmp(&a->ck.g.b, &b->ck.g.b, sizeof(ck_board_t)) && playing());
    /* messages of a stranger do nothing */
    uint8_t cl[3] = {0, 0, MBR_RESIGN};
    wr16(cl, a->gp.session);
    mbp_msg_t m = {.type = MBP_GAME_CLOSE, .body = cl, .body_len = 3};
    gp_on_game(&a->gp, 0xBADBAD, &m);
    CHECK(a->gp.st == GP_PLAYING);
    /* random bodies of every type: no crash, no wrong board */
    for (int i = 0; i < 20000; i++) {
        uint8_t body[40];
        size_t n = rnd() % sizeof(body);
        for (size_t k = 0; k < n; k++) body[k] = (uint8_t)rnd();
        if (n > 1 && (i & 1)) wr16(body, a->gp.session);
        mbp_msg_t r = {.type = (uint8_t)(0x10 + rnd() % 9), .body = body, .body_len = n};
        strcpy(r.from, "x");
        if (r.type == MBP_GAME_CLOSE) continue;
        gp_on_game(&a->gp, (i & 2) ? NODE[1] : rnd(), &r);
        for (int s = 0; s < CK_SQ; s++) CHECK(a->ck.g.b.sq[s] <= CK_BK);
    }
}

void suite_pair(void);
void suite_pair(void)
{
    RUN(games);
    RUN(move_during_recovery);
    RUN(sync_repairs);
    RUN(broadcast_invitation);
    RUN(refusals);
    RUN(tampering);
}
