#include "comm.h"
#include <stdio.h>
#include <string.h>

static uint32_t rnd(comm_t *c)
{
    c->rng ^= c->rng << 13;
    c->rng ^= c->rng >> 17;
    c->rng ^= c->rng << 5;
    return c->rng;
}

/* --------------------------------------------------------------- clock */
void comm_set_clock(comm_t *c, uint32_t unix_s, uint8_t src, uint32_t now)
{
    if (unix_s < 1700000000u || src < c->clk_src) return; /* before 2023: not set */
    c->clk_unix = unix_s;
    c->clk_ms = now;
    c->clk_src = src;
}

uint32_t comm_unix(const comm_t *c, uint32_t now)
{
    return c->clk_src ? c->clk_unix + (now - c->clk_ms) / 1000u : 0;
}

static void clock_roll(comm_t *c, uint32_t now)
{
    uint32_t s = (now - c->clk_ms) / 1000u;
    if (c->clk_src && s > 3600) { /* keep the millisecond difference far from wrapping */
        c->clk_unix += s;
        c->clk_ms += s * 1000u;
    }
}

/* -------------------------------------------------------------- output */
static outq_t *q_new(comm_t *c, uint32_t node, uint8_t type, const uint8_t *body, size_t len,
                     uint32_t now)
{
    if (len > sizeof(c->q[0].body)) return NULL;
    for (int i = 0; i < COMM_OUTQ; i++) {
        outq_t *q = &c->q[i];
        if (q->st != OQ_FREE) continue;
        memset(q, 0, sizeof(*q));
        q->st = OQ_QUEUED;
        q->type = type;
        q->node = node;
        q->id = c->next_id++;
        if (++c->next_handle == 0) c->next_handle = 1;
        q->handle = c->next_handle;
        q->t = now;
        q->want_ack = node != MTC_BROADCAST && mbp_needs_ack(type);
        q->body_len = (uint8_t)len;
        if (len) memcpy(q->body, body, len);
        if (node != MTC_BROADCAST) {
            peer_t *p = roster_find(&c->peers, node);
            /* a name that came from the radio's list may be no valid nickname */
            snprintf(q->to, sizeof(q->to), "%s", p && mbp_nick_ok(p->nick) ? p->nick : "?");
        }
        return q;
    }
    return NULL;
}

uint32_t comm_send(comm_t *c, uint32_t node, uint8_t type, const uint8_t *body, size_t len,
                   uint32_t now)
{
    outq_t *q = q_new(c, node, type, body, len, now);
    return q ? q->handle : 0;
}

void comm_cancel(comm_t *c, uint32_t handle)
{
    for (int i = 0; i < COMM_OUTQ; i++)
        if (c->q[i].st != OQ_FREE && c->q[i].handle == handle) c->q[i].st = OQ_FREE;
}

uint32_t comm_chat(comm_t *c, uint32_t node, const char *text, uint32_t now)
{
    size_t len = strlen(text);
    if (len == 0 || len > MBP_TEXT_MAX) return 0;
    outq_t *q = q_new(c, node, MBP_TEXT, (const uint8_t *)text, len, now);
    if (!q) return 0;
    chat_msg_t *m = chat_add(&c->chat);
    m->node = node;
    m->out = 1;
    m->direct = node != MTC_BROADCAST;
    m->status = CS_QUEUED;
    m->t_ms = now;
    m->unix_s = comm_unix(c, now);
    if (m->direct) roster_label(&c->peers, node, m->nick, sizeof(m->nick));
    chat_set_text(m, text, len);
    q->chat = m->serial;
    return m->serial;
}

bool comm_hello(comm_t *c, bool ask, uint32_t now)
{
    if (c->hello_used && now - c->t_hello < COMM_HELLO_GAP_MS) return false;
    uint8_t b[2] = {c->games, ask};
    if (!comm_send(c, MTC_BROADCAST, MBP_HELLO, b, 2, now)) return false;
    c->t_hello = now;
    c->hello_used = true;
    return true;
}

int comm_queued(const comm_t *c)
{
    int n = 0;
    for (int i = 0; i < COMM_OUTQ; i++) n += c->q[i].st != OQ_FREE;
    return n;
}

static void finish(comm_t *c, outq_t *q, comm_tx_t res, uint8_t ack, uint8_t err)
{
    uint32_t handle = q->handle;
    uint8_t type = q->type;
    q->st = OQ_FREE;
    if (res == COMM_TX_FAILED) c->tx_failed++;
    if (q->chat) {
        /* the other radio has it, only its Meshboy did not answer: not a failure */
        chat_set_status(&c->chat, q->chat, res == COMM_TX_DELIVERED ? CS_READ
                                           : q->reached && err == MT_ERR_TIMEOUT ? CS_HEARD : CS_FAILED, err);
    } else if (type >= MBP_GAME_INVITE && c->hooks.on_game_tx) {
        c->hooks.on_game_tx(c->hooks.ctx, handle, type, res, ack);
    }
}

static void q_transmit(comm_t *c, outq_t *q, uint32_t now)
{
    static uint8_t buf[MBP_MAX];
    mbp_msg_t m;
    memset(&m, 0, sizeof(m));
    uint32_t u = comm_unix(c, now);
    m.type = q->type;
    m.flags = (uint8_t)((u ? MBF_UNIX : 0) | (q->want_ack ? MBF_WANT_ACK : 0) |
                        (q->tries ? MBF_REPEAT : 0));
    m.id = q->id;
    m.time = u ? u : now / 1000u;
    memcpy(m.from, c->nick, sizeof(m.from));
    memcpy(m.to, q->to, sizeof(m.to));
    /* on the channel only the address tells who is meant: use the node number,
     * which is unique and known even before the first message */
    if (q->on_channel) snprintf(m.to, sizeof(m.to), "!%08lx", (unsigned long)q->node);
    m.body = q->body;
    m.body_len = q->body_len;
    size_t n = mbp_encode(&m, buf, sizeof(buf));
    if (n == 0) {
        finish(c, q, COMM_TX_FAILED, 0, MT_ERR_TOO_LARGE);
        return;
    }
    bool to_all = q->node == MTC_BROADCAST || q->on_channel;
    /* Always with want_ack. Meshtastic 2.6.5 sends an addressed packet without it
     * either once or, knowing the next hop, always twice; with it the radio repeats
     * the packet until it has arrived. */
    q->packet = mtc_send(&c->mt, now, to_all ? MTC_BROADCAST : q->node, MT_PORT_PRIVATE, buf, n,
                         true, false);
    if (!q->packet) return; /* link went down: stays queued */
    c->t_air = now;
    c->air_used = true;
    q->tries++;
    c->tx_msgs++;
    if (q->tries > 1) c->tx_repeats++;
    q->radio_ok = false;
    q->t = now;
    if (q->type == MBP_ACK || q->type == MBP_HELLO) {
        q->st = OQ_FREE;
        return;
    }
    q->st = OQ_WAIT;
    if (q->chat) chat_set_status(&c->chat, q->chat, CS_SENT, 0);
}

static void q_again(comm_t *c, outq_t *q, uint32_t now, uint8_t err)
{
    if (q->tries >= COMM_TRIES) {
        finish(c, q, COMM_TX_FAILED, 0, err);
        return;
    }
    q->st = OQ_QUEUED;
    q->t = now;
}

static void outq_tick(comm_t *c, uint32_t now)
{
    bool waiting = false;
    for (int i = 0; i < COMM_OUTQ; i++) {
        outq_t *q = &c->q[i];
        if (q->st != OQ_WAIT) continue;
        if (q->want_ack) {
            waiting = true;
            if (now - q->t > (q->radio_ok ? COMM_ACK_LATE_MS : COMM_ACK_WAIT_MS))
                q_again(c, q, now, MT_ERR_TIMEOUT);
        } else if (now - q->t > COMM_RADIO_WAIT_MS) {
            /* broadcast: sent, but no relay was heard. There is nobody to
             * confirm it, so this is not a failure. */
            uint32_t chat = q->chat;
            if (chat) q->st = OQ_FREE;
            else finish(c, q, COMM_TX_DELIVERED, 0, 0);
        }
    }
    if (!mtc_can_send(&c->mt)) return;
    if (c->air_used && now - c->t_air < COMM_GAP_MS) return;
    if (c->heard) {
        uint32_t p = c->mt.r.preset; /* LONG_SLOW, VERY_LONG_SLOW, LONG_MODERATE */
        if (now - c->t_heard < (p == 1 || p == 2 || p == 7 ? COMM_QUIET_SLOW_MS : COMM_QUIET_MS)) return;
        c->heard = false;
    }
    /* confirmations first, then first-in first-out */
    outq_t *best = NULL;
    for (int i = 0; i < COMM_OUTQ; i++) {
        outq_t *q = &c->q[i];
        if (q->st != OQ_QUEUED) continue;
        if (q->duty && now - q->t < COMM_DUTY_WAIT_MS) continue;
        /* a HELLO now could drown the confirmation that is on its way to us */
        if (waiting && q->type == MBP_HELLO) continue;
        bool a = q->type == MBP_ACK, b = best && best->type == MBP_ACK;
        if (!best || (a && !b) || (a == b && (int32_t)(q->handle - best->handle) < 0)) best = q;
    }
    if (best) q_transmit(c, best, now);
}

/* --------------------------------------------------------------- input */
static void send_ack(comm_t *c, uint32_t node, uint16_t id, uint8_t code, bool on_channel,
                     uint32_t now)
{
    uint8_t b[3];
    wr16(b, id);
    b[2] = code;
    for (int i = 0; i < COMM_OUTQ; i++) { /* the same confirmation is already waiting */
        outq_t *q = &c->q[i];
        if (q->st == OQ_QUEUED && q->type == MBP_ACK && q->node == node && rd16(q->body) == id) return;
    }
    outq_t *q = q_new(c, node, MBP_ACK, b, 3, now);
    if (q) q->on_channel = on_channel;
}

static void got_ack(comm_t *c, uint32_t node, const mbp_msg_t *m)
{
    if (m->body_len < 3) return;
    uint16_t id = rd16(m->body);
    uint8_t code = m->body[2];
    for (int i = 0; i < COMM_OUTQ; i++) {
        outq_t *q = &c->q[i];
        if (q->st == OQ_FREE || !q->want_ack || q->tries == 0 || q->node != node || q->id != id) continue;
        if (code == MBA_OK) finish(c, q, COMM_TX_DELIVERED, code, 0);
        else finish(c, q, COMM_TX_REFUSED, code, MT_ERR_GOT_NAK);
        return;
    }
}

static seen_t *seen_find(comm_t *c, uint32_t node, uint16_t id, uint8_t type, uint32_t now)
{
    for (int i = 0; i < COMM_DEDUPE; i++) {
        seen_t *s = &c->seen[i];
        if (s->used && now - s->t > COMM_DEDUPE_MS) s->used = false;
        if (s->used && s->node == node && s->id == id && s->type == type) return s;
    }
    return NULL;
}

static seen_t *seen_add(comm_t *c, uint32_t node, uint16_t id, uint8_t type, uint32_t now)
{
    seen_t *s = &c->seen[0];
    for (int i = 0; i < COMM_DEDUPE; i++) {
        if (!c->seen[i].used) { s = &c->seen[i]; break; }
        if ((int32_t)(c->seen[i].t - s->t) < 0) s = &c->seen[i];
    }
    *s = (seen_t){node, now, id, type, MBA_OK, true};
    return s;
}

static void incoming_chat(comm_t *c, const mtc_packet_t *p, const char *text, size_t len,
                          uint32_t unix_s, bool direct, bool plain)
{
    chat_msg_t *e = chat_add(&c->chat);
    e->node = p->from;
    e->t_ms = c->now;
    e->unix_s = unix_s;
    e->direct = direct;
    e->plain = plain;
    roster_label(&c->peers, p->from, e->nick, sizeof(e->nick));
    chat_set_text(e, text, len);
    c->unread++;
    if (c->hooks.on_chat) c->hooks.on_chat(c->hooks.ctx, e);
}

static void note_peer(comm_t *c, const mtc_packet_t *p, const mbp_msg_t *m)
{
    peer_t *e = roster_touch(&c->peers, p->from, c->now);
    e->snr_x4 = (int16_t)(p->snr * 4.0f);
    e->rssi = (int16_t)p->rssi;
    e->hops = p->hop_start >= p->hop_limit ? (uint8_t)(p->hop_start - p->hop_limit) : 0;
    if (m) {
        e->meshboy = true;
        roster_set_nick(&c->peers, e, m->from);
    }
}

static void on_packet(void *ctx, const mtc_packet_t *p)
{
    comm_t *c = ctx;
    uint32_t now = c->now;
    if (p->rx_time) comm_set_clock(c, p->rx_time, CLK_RADIO, now);
    c->heard = true; /* our radio answers this packet, or relays it */
    c->t_heard = now;
    if (p->portnum == MT_PORT_TEXT) { /* ordinary Meshtastic text: shown, never confirmed */
        note_peer(c, p, NULL);
        c->rx_msgs++;
        incoming_chat(c, p, (const char *)p->payload, p->len, comm_unix(c, now),
                      p->to != MTC_BROADCAST, true);
        return;
    }
    if (p->portnum != MT_PORT_PRIVATE) return;
    mbp_msg_t m;
    mbp_dec_t d = mbp_decode(p->payload, p->len, &m);
    if (d != MBP_OK) {
        if (d == MBP_DAMAGED) c->rx_damaged++;
        else c->rx_foreign++;
        return;
    }
    if (m.flags & MBF_UNIX) comm_set_clock(c, m.time, CLK_PEER, now);
    bool on_channel = p->to == MTC_BROADCAST;
    if (on_channel && m.to[0]) { /* addressed, but sent on the channel: is it for us? */
        char id[12];
        snprintf(id, sizeof(id), "!%08lx", (unsigned long)c->mt.r.node);
        if (strcmp(m.to, id) && strcmp(m.to, c->nick)) return;
    }
    if (m.type == MBP_ACK) {
        got_ack(c, p->from, &m);
        return;
    }
    seen_t *s = seen_find(c, p->from, m.id, m.type, now);
    bool repeat = s != NULL;
    if (repeat) {
        c->rx_repeats++;
        s->t = now;
    } else {
        c->rx_msgs++;
        note_peer(c, p, &m);
        s = seen_add(c, p->from, m.id, m.type, now);
        bool direct = m.to[0] != '\0';
        if (m.type == MBP_TEXT) {
            incoming_chat(c, p, (const char *)m.body, m.body_len,
                          (m.flags & MBF_UNIX) ? m.time : comm_unix(c, now), direct, false);
        } else if (m.type == MBP_HELLO) {
            peer_t *e = roster_find(&c->peers, p->from);
            if (e && m.body_len >= 1) e->games = m.body[0];
            if (m.body_len >= 2 && m.body[1] && !c->hello_reply) {
                /* answer at a random moment, so that several devices do not collide */
                c->hello_reply = true;
                c->hello_reply_at = now + 1000u + rnd(c) % 9000u;
            }
        } else if (m.type >= MBP_GAME_INVITE && m.type <= MBP_GAME_STATE && c->hooks.on_game) {
            s->ack = (uint8_t)c->hooks.on_game(c->hooks.ctx, p->from, &m);
        } else {
            s->ack = MBA_UNSUPPORTED;
        }
    }
    if (m.flags & MBF_WANT_ACK) send_ack(c, p->from, m.id, s->ack, on_channel, now);
}

static void on_routing(void *ctx, uint32_t request_id, uint32_t from, uint32_t error)
{
    comm_t *c = ctx;
    uint32_t now = c->now;
    for (int i = 0; i < COMM_OUTQ; i++) {
        outq_t *q = &c->q[i];
        if (q->st != OQ_WAIT || q->packet != request_id) continue;
        switch (error) {
        case MT_ERR_NONE:
            if (!q->radio_ok) q->t = now;
            q->radio_ok = true;
            if (from == q->node) q->reached = true;
            if (q->chat) chat_set_status(&c->chat, q->chat, CS_HEARD, 0);
            if (!q->want_ack) {
                if (q->chat) q->st = OQ_FREE;
                else finish(c, q, COMM_TX_DELIVERED, 0, 0);
            }
            break;
        case MT_ERR_PKI_FAILED:
        case MT_ERR_PKI_UNKNOWN_PUBKEY:
        case MT_ERR_PKI_SEND_FAIL:
        case MT_ERR_NO_CHANNEL:
            if (!q->on_channel && q->node != MTC_BROADCAST) {
                q->on_channel = true;
                q->tries--; /* a different way, not another try */
                q->st = OQ_QUEUED;
                q->t = now;
            } else {
                finish(c, q, COMM_TX_FAILED, 0, (uint8_t)error);
            }
            break;
        case MT_ERR_DUTY_CYCLE:
            q->tries--;
            if (++q->duty > 60) {
                finish(c, q, COMM_TX_FAILED, 0, (uint8_t)error);
            } else {
                q->st = OQ_QUEUED;
                q->t = now;
                if (q->chat) chat_set_status(&c->chat, q->chat, CS_QUEUED, MT_ERR_DUTY_CYCLE);
            }
            break;
        case MT_ERR_TOO_LARGE:
        case MT_ERR_NO_INTERFACE:
            finish(c, q, COMM_TX_FAILED, 0, (uint8_t)error);
            break;
        case MT_ERR_MAX_RETRANSMIT:
            /* Broadcast: no relay heard it, but a direct neighbour may have.
             * Addressed: wait for MBP_ACK a little longer, then repeat. */
            if (!q->want_ack) {
                if (q->chat) q->st = OQ_FREE;
                else finish(c, q, COMM_TX_DELIVERED, 0, 0);
            } else {
                q_again(c, q, now, (uint8_t)error);
            }
            break;
        default:
            break; /* decided by the MBP_ACK timeout */
        }
        return;
    }
}

static void on_node(void *ctx, const mtc_node_t *n)
{
    comm_t *c = ctx;
    if (n->has_user)
        roster_known(&c->peers, n->num, n->long_name[0] ? n->long_name : n->short_name, n->last_heard);
}

void comm_init(comm_t *c, void (*write)(void *ctx, const uint8_t *data, size_t len),
               const comm_hooks_t *h, uint32_t seed)
{
    memset(c, 0, sizeof(*c));
    const mtc_io_t io = {write, on_packet, on_routing, on_node, NULL};
    c->rng = seed ? seed : 0x4D42u;
    mtc_init(&c->mt, &io, c, rnd(c));
    chat_init(&c->chat);
    roster_init(&c->peers);
    if (h) c->hooks = *h;
    /* random start: a restarted device must not repeat ids its friends remember */
    c->next_id = (uint16_t)rnd(c);
    snprintf(c->nick, sizeof(c->nick), "Meshboy");
}

void comm_set_nick(comm_t *c, const char *nick)
{
    if (mbp_nick_ok(nick)) snprintf(c->nick, sizeof(c->nick), "%s", nick);
}

void comm_rx(comm_t *c, const uint8_t *data, size_t len, uint32_t now)
{
    c->now = now;
    mtc_rx(&c->mt, data, len, now);
}

void comm_tick(comm_t *c, uint32_t now)
{
    c->now = now;
    clock_roll(c, now);
    mtc_tick(&c->mt, now);
    if (c->hello_reply && (int32_t)(now - c->hello_reply_at) >= 0) {
        uint8_t b[2] = {c->games, 0};
        c->hello_reply = false;
        comm_send(c, MTC_BROADCAST, MBP_HELLO, b, 2, now);
    }
    outq_tick(c, now);
}
