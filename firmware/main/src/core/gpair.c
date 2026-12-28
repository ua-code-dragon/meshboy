#include "gpair.h"
#include <string.h>

static void event(gpair_t *g, gp_event_t e)
{
    g->gen++;
    if (g->on_event) g->on_event(g->ev_ctx, e);
}

static const gp_rules_t *find_rules(const gpair_t *g, uint8_t game)
{
    for (const gp_rules_t *const *r = g->rules; *r; r++)
        if ((*r)->game == game) return *r;
    return NULL;
}

void gp_init(gpair_t *g, comm_t *c, const gp_rules_t *const *rules, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->c = c;
    g->rules = rules;
    g->rng = seed | 1u;
    c->games = 0;
    for (const gp_rules_t *const *r = rules; *r; r++) c->games |= (uint8_t)(1u << ((*r)->game - 1));
}

const char *gp_state_name(gp_state_t s)
{
    static const char *const k[] = {"IDLE", "INVITING", "SEATING", "CHOOSING", "WAIT START",
                                    "PLAYING", "OVER"};
    return (unsigned)s < sizeof(k) / sizeof(k[0]) ? k[s] : "?";
}

static void reset_session(gpair_t *g, uint32_t now)
{
    if (g->tx) comm_cancel(g->c, g->tx);
    g->tx = 0;
    g->ply = 0;
    g->move_open = g->stalled = g->want_state = g->send_state = g->by_peer = false;
    g->retries = g->resyncs = 0;
    g->reason = MBR_NONE;
    g->t = now;
}

static bool tx(gpair_t *g, uint32_t node, uint8_t type, const uint8_t *body, size_t len, uint32_t now)
{
    uint32_t h = comm_send(g->c, node, type, body, len, now);
    if (!h) return false;
    g->tx = h;
    g->tx_type = type;
    return true;
}

/* Close messages are fire-and-forget: the session is already over here. */
static void tell_closed(gpair_t *g, uint32_t node, uint16_t session, uint8_t reason, uint32_t now)
{
    uint8_t b[3];
    wr16(b, session);
    b[2] = reason;
    comm_send(g->c, node, MBP_GAME_CLOSE, b, 3, now);
}

static void over(gpair_t *g, uint8_t reason, bool by_peer)
{
    if (g->tx) comm_cancel(g->c, g->tx);
    g->tx = 0;
    g->move_open = g->stalled = g->want_state = g->send_state = false;
    g->st = GP_OVER;
    g->reason = reason;
    g->by_peer = by_peer;
    g->dead_peer = g->peer;
    g->dead_session = g->session;
    event(g, GPE_CLOSED);
}

/* -------------------------------------------------------------- actions */
bool gp_invite(gpair_t *g, uint32_t node, uint8_t game, uint32_t now)
{
    const gp_rules_t *r = find_rules(g, game);
    if (gp_busy(g) || !r) return false;
    reset_session(g, now);
    g->rng ^= g->rng << 13; g->rng ^= g->rng >> 17; g->rng ^= g->rng << 5;
    g->session = (uint16_t)(g->rng ^ now);
    g->r = r;
    g->peer = node;
    g->to_all = node == MTC_BROADCAST;
    g->host = true;
    uint8_t b[4];
    wr16(b, g->session);
    b[2] = game;
    b[3] = r->version;
    if (!tx(g, node, MBP_GAME_INVITE, b, 4, now)) return false;
    g->st = GP_INVITING;
    g->gen++;
    return true;
}

bool gp_accept(gpair_t *g, int i, uint32_t now)
{
    if (i < 0 || i >= GP_INVITES || !g->inv[i].used) return false;
    if (g->st == GP_INVITING) gp_leave(g, MBR_CANCELLED, now); /* our own invitation */
    if (gp_busy(g)) return false;
    gp_invite_t v = g->inv[i];
    const gp_rules_t *r = find_rules(g, v.game);
    if (!r) return false;
    reset_session(g, now);
    g->r = r;
    g->peer = v.node;
    g->session = v.session;
    g->host = false;
    g->to_all = false;
    uint8_t b[2];
    wr16(b, v.session);
    if (!tx(g, v.node, MBP_GAME_ACCEPT, b, 2, now)) return false;
    g->inv[i].used = false;
    g->st = GP_SEATING;
    g->gen++;
    return true;
}

void gp_decline(gpair_t *g, int i, uint32_t now)
{
    if (i < 0 || i >= GP_INVITES || !g->inv[i].used) return;
    uint8_t b[3];
    wr16(b, g->inv[i].session);
    b[2] = MBR_DECLINED;
    /* refusing an invitation to everyone would only fill the air */
    if (!g->inv[i].to_all) comm_send(g->c, g->inv[i].node, MBP_GAME_REJECT, b, 3, now);
    g->inv[i].used = false;
    g->gen++;
}

bool gp_start(gpair_t *g, uint8_t my_colour, uint32_t now)
{
    if (g->st != GP_CHOOSING) return false;
    uint8_t b[4];
    wr16(b, g->session);
    b[2] = g->r->game;
    b[3] = my_colour;
    if (!tx(g, g->peer, MBP_GAME_START, b, 4, now)) return false;
    g->my_colour = my_colour;
    g->st = GP_PLAYING;
    g->ply = 0;
    g->r->begin(g->r->ctx, my_colour, true);
    event(g, GPE_STARTED);
    return true;
}

static bool send_move(gpair_t *g, uint32_t now)
{
    uint8_t b[4 + GP_DATA_MAX];
    wr16(b, g->session);
    wr16(b + 2, g->ply);
    memcpy(b + 4, g->move, g->move_len);
    return tx(g, g->peer, MBP_GAME_MOVE, b, 4u + g->move_len, now);
}

bool gp_move(gpair_t *g, const uint8_t *data, size_t len, uint32_t now)
{
    if (g->st != GP_PLAYING || g->move_open || len > GP_DATA_MAX) return false;
    memcpy(g->move, data, len);
    g->move_len = (uint8_t)len;
    g->move_open = true; /* sent by gp_tick() as soon as START is confirmed */
    g->stalled = false;
    g->retries = 0;
    g->ply++;
    g->t = now;
    g->gen++;
    return true;
}

bool gp_sync(gpair_t *g)
{
    if (g->st != GP_PLAYING) return false;
    if (g->move_open) { /* our move is the news: send it again right away */
        g->stalled = false;
        g->retries = 0;
    } else {
        g->want_state = true;
    }
    g->gen++;
    return true;
}

void gp_leave(gpair_t *g, uint8_t reason, uint32_t now)
{
    if (!gp_busy(g)) {
        g->st = GP_IDLE;
        g->gen++;
        return;
    }
    bool tell = !(g->st == GP_INVITING && g->to_all);
    uint32_t peer = g->peer;
    over(g, reason, false);
    if (tell) tell_closed(g, peer, g->session, reason, now);
}

int gp_invites(const gpair_t *g)
{
    int n = 0;
    for (int i = 0; i < GP_INVITES; i++) n += g->inv[i].used;
    return n;
}

/* ------------------------------------------------------------- incoming */
static mbp_ack_t got_invite(gpair_t *g, uint32_t node, const mbp_msg_t *m)
{
    if (m->body_len < 4) return MBA_UNSUPPORTED;
    const gp_rules_t *r = find_rules(g, m->body[2]);
    if (!r || r->version != m->body[3]) return MBA_UNSUPPORTED;
    gp_invite_t *v = NULL;
    for (int i = 0; i < GP_INVITES; i++) /* a new invitation replaces the old one */
        if (g->inv[i].used && g->inv[i].node == node) v = &g->inv[i];
    for (int i = 0; !v && i < GP_INVITES; i++)
        if (!g->inv[i].used) v = &g->inv[i];
    if (!v) return MBA_REFUSED;
    *v = (gp_invite_t){node, g->c->now, rd16(m->body), m->body[2], true, m->to[0] == '\0'};
    event(g, GPE_INVITE);
    return MBA_OK;
}

static mbp_ack_t got_state(gpair_t *g, uint32_t node, const mbp_msg_t *m)
{
    /* session u16, game u8, colour of the receiver u8, ply u16, flags u8, data */
    if (m->body_len < 7) return MBA_UNSUPPORTED;
    uint16_t session = rd16(m->body), ply = rd16(m->body + 4);
    const gp_rules_t *r = find_rules(g, m->body[2]);
    if (!r) return MBA_UNSUPPORTED;
    bool ours = gp_busy(g) && g->st == GP_PLAYING && g->peer == node && g->session == session;
    if (!ours) {
        if (gp_busy(g)) return MBA_REFUSED;
        if (g->dead_peer == node && g->dead_session == session) return MBA_REFUSED;
    } else if (ply < g->ply) {
        /* The other side is behind. If our move is still open it will be sent
         * anyway; if not, it was lost somewhere: send the whole position. */
        if (!g->move_open) g->send_state = true;
        return MBA_OK;
    } else if (ply == g->ply && g->resyncs == 0) {
        return MBA_OK; /* nothing new in it */
    }
    if (!r->load(r->ctx, m->body + 7, m->body_len - 7, m->body[3])) return MBA_UNSUPPORTED;
    if (!ours) reset_session(g, g->c->now);
    g->r = r;
    g->peer = node;
    g->session = session;
    g->host = (m->body[6] & 1) != 0;
    g->my_colour = m->body[3];
    g->ply = ply;
    g->move_open = false;
    g->want_state = false;
    g->st = GP_PLAYING;
    event(g, GPE_RESTORED);
    if (r->over(r->ctx)) over(g, MBR_FINISHED, false);
    return MBA_OK;
}

mbp_ack_t gp_on_game(gpair_t *g, uint32_t node, const mbp_msg_t *m)
{
    if (m->type == MBP_GAME_INVITE) return got_invite(g, node, m);
    if (m->type == MBP_GAME_STATE) return got_state(g, node, m);
    if (m->body_len < 2) return MBA_UNSUPPORTED;
    uint16_t session = rd16(m->body);
    bool mine = g->st != GP_IDLE && g->session == session && g->peer == node;

    switch (m->type) {
    case MBP_GAME_ACCEPT:
        if (g->st == GP_INVITING && g->session == session && (g->to_all || g->peer == node)) {
            if (g->tx) comm_cancel(g->c, g->tx); /* the invitation has done its work */
            g->tx = 0;
            g->peer = node;
            g->st = GP_WAIT_START;
            g->t = g->c->now;
            event(g, GPE_SEATED);
            return MBA_OK;
        }
        if (mine && g->st == GP_WAIT_START) return MBA_OK;
        return g->session == session && g->host && gp_busy(g) ? MBA_REFUSED : MBA_NO_SESSION;
    case MBP_GAME_REJECT:
        if (mine && g->st == GP_INVITING && !g->to_all)
            over(g, m->body_len > 2 ? m->body[2] : (uint8_t)MBR_DECLINED, true);
        return MBA_OK;
    case MBP_GAME_START:
        if (m->body_len < 4 || m->body[3] > 1) return MBA_UNSUPPORTED;
        if (!mine) return MBA_NO_SESSION;
        if (g->st == GP_WAIT_START) {
            g->my_colour = m->body[3] ^ 1u;
            g->ply = 0;
            g->st = GP_PLAYING;
            g->r->begin(g->r->ctx, g->my_colour, false);
            event(g, GPE_STARTED);
        }
        return g->st == GP_PLAYING ? MBA_OK : MBA_NO_SESSION;
    case MBP_GAME_MOVE: {
        if (m->body_len < 4) return MBA_UNSUPPORTED;
        uint16_t ply = rd16(m->body + 2);
        if (!mine) {
            return g->dead_peer == node && g->dead_session == session ? MBA_REFUSED : MBA_NO_SESSION;
        }
        if (ply <= g->ply && (g->st == GP_PLAYING || g->st == GP_OVER)) return MBA_OK; /* known */
        if (g->st != GP_PLAYING) return MBA_REFUSED;
        if (ply != g->ply + 1 || !g->r->peer_move(g->r->ctx, m->body + 4, m->body_len - 4)) {
            if (++g->resyncs > 3) {
                uint32_t peer = g->peer;
                over(g, MBR_DESYNC, false);
                tell_closed(g, peer, session, MBR_DESYNC, g->c->now);
            } else {
                g->want_state = true;
            }
            return MBA_REFUSED;
        }
        g->ply = ply;
        /* an answer proves that our previous move arrived */
        if (g->move_open) {
            if (g->tx && g->tx_type == MBP_GAME_MOVE) {
                comm_cancel(g->c, g->tx);
                g->tx = 0;
            }
            g->move_open = false;
        }
        g->stalled = false;
        g->resyncs = 0;
        event(g, GPE_PEER_MOVE);
        if (g->r->over(g->r->ctx)) over(g, MBR_FINISHED, false);
        return MBA_OK;
    }
    case MBP_GAME_CLOSE:
        for (int i = 0; i < GP_INVITES; i++)
            if (g->inv[i].used && g->inv[i].node == node && g->inv[i].session == session) {
                g->inv[i].used = false;
                g->gen++;
            }
        if (mine && gp_busy(g)) over(g, m->body_len > 2 ? m->body[2] : (uint8_t)MBR_NONE, true);
        return MBA_OK;
    case MBP_GAME_STATE_REQ:
        if (!mine || g->st != GP_PLAYING) {
            return g->dead_peer == node && g->dead_session == session ? MBA_REFUSED : MBA_NO_SESSION;
        }
        g->send_state = true;
        return MBA_OK;
    default:
        return MBA_UNSUPPORTED;
    }
}

void gp_on_tx(gpair_t *g, uint32_t handle, uint8_t type, comm_tx_t res, uint8_t ack)
{
    uint32_t now = g->c->now;
    if (!g->tx || handle != g->tx) return;
    g->tx = 0;
    g->gen++;
    bool lost = res == COMM_TX_REFUSED && ack == MBA_NO_SESSION;
    switch (type) {
    case MBP_GAME_INVITE:
        if (g->st != GP_INVITING || g->to_all) break;
        if (res == COMM_TX_REFUSED) over(g, ack == MBA_UNSUPPORTED ? MBR_UNSUPPORTED : MBR_BUSY, true);
        else if (res == COMM_TX_FAILED) over(g, MBR_TIMEOUT, false);
        break;
    case MBP_GAME_ACCEPT:
        if (g->st != GP_SEATING) break;
        if (res == COMM_TX_DELIVERED) {
            g->st = GP_CHOOSING;
            event(g, GPE_SEATED);
        } else {
            over(g, res == COMM_TX_FAILED ? MBR_TIMEOUT : lost ? MBR_CANCELLED : MBR_TAKEN,
                 res == COMM_TX_REFUSED);
        }
        break;
    case MBP_GAME_START:
        if (g->st != GP_PLAYING) break;
        if (res != COMM_TX_DELIVERED) over(g, lost ? MBR_CANCELLED : MBR_TIMEOUT, lost);
        break;
    case MBP_GAME_MOVE:
        if (g->st != GP_PLAYING || !g->move_open) break;
        if (res == COMM_TX_DELIVERED) {
            g->move_open = false;
            g->stalled = false;
            g->resyncs = 0;
            if (g->r->over(g->r->ctx)) over(g, MBR_FINISHED, false);
        } else if (lost) {
            g->send_state = true; /* the other device restarted: give it the game back */
        } else if (res == COMM_TX_REFUSED) {
            /* Boards differ: the other side asks for ours with STATE_REQ. If the
             * game was left there, its CLOSE message ends it here too. */
            if (!g->retries) g->retries = 1; /* do not repeat the move meanwhile */
            g->t = now;
        } else {
            g->t = now;
            if (++g->retries > GP_RETRIES) g->stalled = true;
            else if (g->retries == 1) event(g, GPE_STALLED);
        }
        break;
    case MBP_GAME_STATE:
        if (g->st != GP_PLAYING) break;
        if (res == COMM_TX_REFUSED) {
            over(g, MBR_NO_SESSION, true);
        } else if (res == COMM_TX_DELIVERED) {
            /* The position contains our last move only if it was sent after that
             * move. A move made meanwhile is still to be sent. */
            if (g->state_ply == g->ply) g->move_open = false;
            g->stalled = false;
            if (!g->move_open && g->r->over(g->r->ctx)) over(g, MBR_FINISHED, false);
        } else if (!g->move_open) {
            g->stalled = true;
        }
        break;
    case MBP_GAME_STATE_REQ:
        if (g->st != GP_PLAYING) break;
        if (lost) g->send_state = true;
        else if (res == COMM_TX_REFUSED) over(g, MBR_NO_SESSION, true);
        else if (res == COMM_TX_FAILED) g->stalled = true;
        break;
    }
}

static void send_state(gpair_t *g, uint32_t now)
{
    uint8_t b[7 + GP_DATA_MAX];
    wr16(b, g->session);
    b[2] = g->r->game;
    b[3] = g->my_colour ^ 1u; /* the receiver's colour */
    wr16(b + 4, g->ply);
    b[6] = g->host ? 0 : 1;   /* bit 0: the receiver is the host */
    size_t n = g->r->save(g->r->ctx, b + 7, GP_DATA_MAX);
    if (n && tx(g, g->peer, MBP_GAME_STATE, b, 7 + n, now)) {
        g->send_state = false;
        g->state_ply = g->ply;
    }
}

void gp_tick(gpair_t *g, uint32_t now)
{
    for (int i = 0; i < GP_INVITES; i++)
        if (g->inv[i].used && now - g->inv[i].t > GP_INVITE_MS) {
            g->inv[i].used = false;
            g->gen++;
        }
    if (g->st == GP_INVITING && now - g->t > GP_INVITE_MS) {
        gp_leave(g, MBR_TIMEOUT, now);
        return;
    }
    if (g->st == GP_WAIT_START && now - g->t > GP_START_MS) {
        gp_leave(g, MBR_TIMEOUT, now);
        return;
    }
    if (g->st != GP_PLAYING || g->tx) return;
    if (g->send_state) {
        send_state(g, now);
    } else if (g->want_state) {
        uint8_t b[2];
        wr16(b, g->session);
        if (tx(g, g->peer, MBP_GAME_STATE_REQ, b, 2, now)) g->want_state = false;
    } else if (g->move_open && !g->stalled &&
               (g->retries == 0 || now - g->t > (GP_RETRY_MS << (g->retries - 1)))) {
        send_move(g, now);
    }
}
