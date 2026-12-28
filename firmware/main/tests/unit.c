#include "unit.h"

fr_air_t g_air;
uint32_t g_now;
static unit_t s_u[3];
static int s_n;
static uint32_t s_seed;
const uint32_t NODE[3] = {0x90E9A120u, 0x8FCF2EA0u, 0x12345678u};
static const char *const NICK[3] = {"Оленка", "Тарас", "Bohdan"};

static void host_write(void *ctx, const uint8_t *d, size_t n) { fr_write(&((unit_t *)ctx)->radio, d, n); }
static void deliver(void *ctx, const uint8_t *d, size_t n) { comm_rx(ctx, d, n, g_now); }
static mbp_ack_t on_game(void *ctx, uint32_t node, const mbp_msg_t *m)
{
    return gp_on_game(&((unit_t *)ctx)->gp, node, m);
}
static void on_game_tx(void *ctx, uint32_t h, uint8_t t, comm_tx_t r, uint8_t a)
{
    gp_on_tx(&((unit_t *)ctx)->gp, h, t, r, a);
}
static void on_chat(void *ctx, const chat_msg_t *m) { (void)m; ((unit_t *)ctx)->chats++; }
static void on_event(void *ctx, gp_event_t e) { ((unit_t *)ctx)->events[e]++; }

unit_t *unit(int i) { return &s_u[i]; }

void unit_restart(int i)
{
    unit_t *u = &s_u[i];
    const comm_hooks_t h = {on_game, on_game_tx, on_chat, u};
    comm_init(&u->c, host_write, &h, ++s_seed * 7919u);
    comm_set_nick(&u->c, NICK[i]);
    memset(&u->ck, 0, sizeof(u->ck));
    memset(&u->dt, 0, sizeof(u->dt));
    ckpair_rules(&u->rules, &u->ck);
    dtpair_rules(&u->dt_rules, &u->dt);
    u->table[0] = &u->rules;
    u->table[1] = &u->dt_rules;
    u->table[2] = NULL;
    gp_init(&u->gp, &u->c, u->table, s_seed * 104729u);
    u->gp.on_event = on_event;
    u->gp.ev_ctx = u;
    memset(u->events, 0, sizeof(u->events));
    u->chats = 0;
    mtc_start(&u->c.mt, g_now);
}

void unit_reset(int n, int loss, int dup, uint32_t seed)
{
    memset(s_u, 0, sizeof(s_u));
    s_n = n;
    s_seed = seed;
    g_now = 5000;
    fr_air_init(&g_air, seed * 31u + 1u);
    g_air.loss_pct = loss;
    g_air.dup_pct = dup;
    for (int i = 0; i < n; i++) {
        fr_init(&s_u[i].radio, &g_air, NODE[i], "Meshtastic 2ea0", deliver, &s_u[i]);
        unit_restart(i);
    }
}

void run_ms(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_now += 5;
        fr_tick(&g_air, g_now);
        for (int i = 0; i < s_n; i++) {
            comm_tick(&s_u[i].c, g_now);
            gp_tick(&s_u[i].gp, g_now);
        }
    }
}

bool run_until(bool (*cond)(void), uint32_t max_ms)
{
    for (uint32_t t = 0; t < max_ms && !cond(); t += 50) run_ms(50);
    return cond();
}
