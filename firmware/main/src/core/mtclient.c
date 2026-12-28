#include "mtclient.h"
#include <string.h>
#include "lang/mb_lang.h"
#include "pbuf.h"

#define START1 0x94
#define START2 0xC3

#define WAKE_MS 320        /* > the radio's 250 ms idle poll */
#define SYNC_SILENCE_MS 4000
#define SYNC_MAX_MS 45000
#define BUSY_MS 2500       /* QueueStatus normally comes within 300 ms */
#define PING_MS 45000
#define PING_REPLY_MS 6000
#define REBOOT_MS 25000
#define STEP_TRIES 3

/* AdminMessage fields */
enum { A_GET_METADATA = 12, A_SET_OWNER = 32, A_SET_CHANNEL = 33, A_SET_CONFIG = 34, A_SET_TIME = 43,
       A_BEGIN = 64, A_COMMIT = 65 };
/* settings writer steps, in order */
enum { S_BEGIN = 0, S_OWNER, S_LORA, S_DEVICE, S_CHANNEL, S_COMMIT, S_COUNT };

static uint32_t since(uint32_t now, uint32_t t) { return now - t; }

static uint32_t rnd(mtc_t *m)
{
    m->rng ^= m->rng << 13;
    m->rng ^= m->rng >> 17;
    m->rng ^= m->rng << 5;
    return m->rng ? m->rng : (m->rng = 0x6D657368u);
}

const char *mt_err_name(uint32_t e)
{
    switch (e) {
    case MT_ERR_NONE: return "OK";
    case MT_ERR_NO_ROUTE: return "no route";
    case MT_ERR_GOT_NAK: return "refused";
    case MT_ERR_TIMEOUT: return "timeout";
    case MT_ERR_NO_INTERFACE: return "radio off";
    case MT_ERR_MAX_RETRANSMIT: return "nobody answered";
    case MT_ERR_NO_CHANNEL: return "different channel key";
    case MT_ERR_TOO_LARGE: return "too long";
    case MT_ERR_NO_RESPONSE: return "no response";
    case MT_ERR_DUTY_CYCLE: return "airtime limit, wait";
    case MT_ERR_PKI_FAILED:
    case MT_ERR_PKI_UNKNOWN_PUBKEY:
    case MT_ERR_PKI_SEND_FAIL: return "node key unknown";
    default: return "radio error";
    }
}

const char *mtc_state_name(mtc_state_t s)
{
    static const char *const k[] = {"OFF", "CONNECTING", "READING SETTINGS", "READY",
                                    "WRITING SETTINGS", "RADIO RESTARTING"};
    return (unsigned)s < sizeof(k) / sizeof(k[0]) ? k[s] : "?";
}

const char *mtc_state_text(mtc_state_t s)
{
    static const char *const k[] = {TXT_RADIO_ST_OFF,   TXT_RADIO_ST_CONNECTING, TXT_RADIO_ST_READING,
                                    TXT_RADIO_ST_READY, TXT_RADIO_ST_WRITING,    TXT_RADIO_ST_RESTARTING};
    return (unsigned)s < sizeof(k) / sizeof(k[0]) ? k[s] : "?";
}

const char *mtc_apply_name(mtc_apply_t a)
{
    switch (a) {
    case MTC_AP_NONE: return "";
    case MTC_AP_RUNNING: return "writing settings to the radio...";
    case MTC_AP_OK: return "settings written and read back: OK";
    case MTC_AP_ALREADY: return "the radio already has these settings";
    case MTC_AP_VERIFY_FAILED: return "read back differs: settings NOT accepted";
    case MTC_AP_NO_ANSWER: return "the radio did not confirm the settings";
    case MTC_AP_MANAGED: return "refused: the radio is in managed mode";
    case MTC_AP_NOT_READY: return "the radio is not connected";
    }
    return "?";
}

const char *mtc_apply_text(mtc_apply_t a)
{
    switch (a) {
    case MTC_AP_NONE: return "";
    case MTC_AP_RUNNING: return TXT_RADIO_AP_RUNNING;
    case MTC_AP_OK: return TXT_RADIO_AP_OK;
    case MTC_AP_ALREADY: return TXT_RADIO_AP_ALREADY;
    case MTC_AP_VERIFY_FAILED: return TXT_RADIO_AP_VERIFY_FAILED;
    case MTC_AP_NO_ANSWER: return TXT_RADIO_AP_NO_ANSWER;
    case MTC_AP_MANAGED: return TXT_RADIO_AP_MANAGED;
    case MTC_AP_NOT_READY: return TXT_RADIO_AP_NOT_READY;
    }
    return "?";
}

static void set_state(mtc_t *m, mtc_state_t st, uint32_t now)
{
    m->st = st;
    m->t_state = now;
    if (st != MTC_READY && st != MTC_APPLY) m->busy_id = 0;
    if (m->io.on_state) m->io.on_state(m->ctx, st);
}

void mtc_init(mtc_t *m, const mtc_io_t *io, void *ctx, uint32_t seed)
{
    memset(m, 0, sizeof(*m));
    m->io = *io;
    m->ctx = ctx;
    m->rng = seed ? seed : 1u;
}

/* ------------------------------------------------------------- sending */
/* Scratch buffers are static, not on the 4 KB stack. The client is only used
 * from the main loop. */
static uint8_t s_frame[MTC_TX_MAX], s_data[MTC_TX_MAX], s_pkt[MTC_TX_MAX], s_tr[MTC_TX_MAX];

static bool send_frame(mtc_t *m, uint32_t now, const uint8_t *pb, size_t len)
{
    if (len + 4 > MTC_TX_MAX) return false;
    uint8_t *f = s_frame;
    f[0] = START1;
    f[1] = START2;
    f[2] = (uint8_t)(len >> 8);
    f[3] = (uint8_t)len;
    memcpy(f + 4, pb, len);
    m->io.write(m->ctx, f, len + 4);
    m->tx_bytes += (uint32_t)len + 4u;
    m->tx_frames++;
    m->t_last_tx = now;
    return true;
}

static uint32_t send_packet(mtc_t *m, uint32_t now, uint32_t to, uint32_t portnum,
                            const uint8_t *payload, size_t len, bool want_ack, bool want_response)
{
    pbw_t d, p, t;
    uint32_t id = rnd(m);
    pbw_init(&d, s_data, sizeof(s_data));
    pbw_varint(&d, 1, portnum);
    pbw_bytes(&d, 2, payload, len);
    if (want_response) pbw_varint(&d, 3, 1);
    pbw_init(&p, s_pkt, sizeof(s_pkt));
    pbw_fixed32(&p, 2, to);
    pbw_bytes(&p, 4, s_data, d.len);
    pbw_fixed32(&p, 6, id);
    /* hop_limit 0 would mean "do not relay": always send the radio's own setting */
    pbw_varint(&p, 9, m->r.hop_limit ? m->r.hop_limit : 3);
    if (want_ack) pbw_varint(&p, 10, 1);
    pbw_init(&t, s_tr, sizeof(s_tr));
    pbw_bytes(&t, 1, s_pkt, p.len);
    if (d.err || p.err || t.err || !send_frame(m, now, s_tr, t.len)) return 0;
    m->busy_id = id;
    m->t_busy = now;
    return id;
}

static uint32_t send_admin(mtc_t *m, uint32_t now, const uint8_t *msg, size_t len, bool want_response)
{
    return send_packet(m, now, m->r.node, MT_PORT_ADMIN, msg, len, false, want_response);
}

bool mtc_can_send(const mtc_t *m)
{
    return m->st == MTC_READY && m->busy_id == 0;
}

uint32_t mtc_send(mtc_t *m, uint32_t now, uint32_t to, uint32_t portnum, const uint8_t *payload,
                  size_t len, bool want_ack, bool want_response)
{
    if (!mtc_can_send(m) || len > MTC_PAYLOAD_MAX) return 0;
    return send_packet(m, now, to, portnum, payload, len, want_ack, want_response);
}

bool mtc_set_time(mtc_t *m, uint32_t now, uint32_t unix_time)
{
    uint8_t a[8];
    pbw_t w;
    if (!mtc_can_send(m)) return false;
    pbw_init(&w, a, sizeof(a));
    pbw_fixed32(&w, A_SET_TIME, unix_time);
    return !w.err && send_admin(m, now, a, w.len, false) != 0;
}

static void want_config(mtc_t *m, uint32_t now)
{
    uint8_t b[8];
    pbw_t w;
    /* 69420 is a special nonce ("no node list") in the firmware: avoid it */
    do { m->nonce = rnd(m) & 0x7FFFFFFFu; } while (m->nonce == 69420u || !m->nonce);
    pbw_init(&w, b, sizeof(b));
    pbw_varint(&w, 3, m->nonce);
    send_frame(m, now, b, w.len);
}

void mtc_start(mtc_t *m, uint32_t now)
{
    uint8_t wake[32];
    memset(wake, START2, sizeof(wake));
    m->rxn = 0;
    m->pinged = false;
    m->io.write(m->ctx, wake, sizeof(wake));
    m->tx_bytes += sizeof(wake);
    set_state(m, MTC_WAKE, now);
}

void mtc_stop(mtc_t *m)
{
    m->rxn = 0;
    m->pinged = false;
    m->synced_once = false;
    m->verify = false;
    if (m->apply == MTC_AP_RUNNING) m->apply = MTC_AP_NO_ANSWER;
    set_state(m, MTC_OFF, m->t_state);
}

void mtc_link(mtc_t *m, bool up, uint32_t now)
{
    if (up) mtc_start(m, now);
    else if (m->st != MTC_REBOOT && !m->verify) mtc_stop(m);
}

/* ------------------------------------------------------------- decoding */
static void copy_str(char *out, size_t cap, const pbf_t *f)
{
    size_t n = f->len < cap - 1 ? f->len : cap - 1;
    /* do not cut a UTF-8 character in half */
    if (n < f->len)
        while (n && (f->data[n] & 0xC0) == 0x80) n--;
    memcpy(out, f->data, n);
    out[n] = '\0';
}

static float as_float(uint64_t v)
{
    uint32_t u = (uint32_t)v;
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static void keep_raw(mtc_t *m, uint8_t *dst, size_t cap, uint16_t *n, const pbf_t *f)
{
    if (f->len > cap) {
        m->raw_bad = true;
        *n = 0;
        return;
    }
    if (f->len) memcpy(dst, f->data, f->len);
    *n = (uint16_t)f->len;
}

static void parse_user(const pbf_t *u, char *lname, size_t lcap, char *sname, size_t scap, bool *key)
{
    pbr_t r;
    pbf_t f;
    pbr_init(&r, u->data, u->len);
    while (pbr_next(&r, &f) > 0) {
        if (f.field == 2 && f.wt == PB_LEN) copy_str(lname, lcap, &f);
        else if (f.field == 3 && f.wt == PB_LEN) copy_str(sname, scap, &f);
        else if (f.field == 8 && f.wt == PB_LEN) *key = f.len == 32;
    }
}

static void parse_node(mtc_t *m, const pbf_t *in)
{
    mtc_node_t n;
    pbr_t r;
    pbf_t f;
    memset(&n, 0, sizeof(n));
    pbr_init(&r, in->data, in->len);
    while (pbr_next(&r, &f) > 0) {
        switch (f.field) {
        case 1: n.num = (uint32_t)f.v; break;
        case 2:
            if (f.wt != PB_LEN) break;
            n.has_user = true;
            parse_user(&f, n.long_name, sizeof(n.long_name), n.short_name, sizeof(n.short_name),
                       &n.has_key);
            break;
        case 4: n.snr = as_float(f.v); break;
        case 5: n.last_heard = (uint32_t)f.v; break;
        case 9: n.hops = (uint8_t)f.v; break;
        }
    }
    if (!n.num) return;
    if (n.num == m->r.node) {
        if (n.has_user) {
            memcpy(m->r.long_name, n.long_name, sizeof(m->r.long_name));
            memcpy(m->r.short_name, n.short_name, sizeof(m->r.short_name));
            m->r.have_owner = true;
        }
    } else if (m->io.on_node) {
        m->io.on_node(m->ctx, &n);
    }
}

static void parse_lora(mtc_t *m, const pbf_t *in)
{
    mtc_radio_t *o = &m->r;
    pbr_t r;
    pbf_t f;
    keep_raw(m, m->raw_lora, sizeof(m->raw_lora), &m->n_lora, in);
    o->use_preset = o->tx_enabled = o->override_freq = false;
    o->preset = o->region = o->hop_limit = o->channel_num = 0;
    pbr_init(&r, in->data, in->len);
    while (pbr_next(&r, &f) > 0) {
        switch (f.field) {
        case 1: o->use_preset = f.v != 0; break;
        case 2: o->preset = (uint32_t)f.v; break;
        case 7: o->region = (uint32_t)f.v; break;
        case 8: o->hop_limit = (uint32_t)f.v; break;
        case 9: o->tx_enabled = f.v != 0; break;
        case 11: o->channel_num = (uint32_t)f.v; break;
        case 14: o->override_freq = f.v != 0; break;
        }
    }
    o->have_lora = true;
}

static void parse_config(mtc_t *m, const pbf_t *in)
{
    pbr_t r, q;
    pbf_t f, g;
    pbr_init(&r, in->data, in->len);
    while (pbr_next(&r, &f) > 0) {
        if (f.wt != PB_LEN) continue;
        pbr_init(&q, f.data, f.len);
        switch (f.field) {
        case 1: /* device */
            keep_raw(m, m->raw_dev, sizeof(m->raw_dev), &m->n_dev, &f);
            m->r.role = 0;
            while (pbr_next(&q, &g) > 0)
                if (g.field == 1) m->r.role = (uint32_t)g.v;
            m->r.have_device = true;
            break;
        case 3: /* power: light sleep would stop the radio's UART */
            m->r.power_saving = false;
            while (pbr_next(&q, &g) > 0)
                if (g.field == 1) m->r.power_saving = g.v != 0;
            break;
        case 6:
            parse_lora(m, &f);
            break;
        case 8: /* security: only the flag; the private key is never stored */
            m->r.managed = false;
            while (pbr_next(&q, &g) > 0)
                if (g.field == 4) m->r.managed = g.v != 0;
            break;
        }
    }
}

static void parse_module_config(mtc_t *m, const pbf_t *in)
{
    pbr_t r, q;
    pbf_t f, g;
    pbr_init(&r, in->data, in->len);
    while (pbr_next(&r, &f) > 0) {
        if (f.field != 2 || f.wt != PB_LEN) continue; /* serial module only */
        mtc_radio_t *o = &m->r;
        o->serial_enabled = o->serial_override = false;
        o->serial_rxd = o->serial_txd = o->serial_baud = o->serial_mode = 0;
        pbr_init(&q, f.data, f.len);
        while (pbr_next(&q, &g) > 0) {
            switch (g.field) {
            case 1: o->serial_enabled = g.v != 0; break;
            case 3: o->serial_rxd = (uint32_t)g.v; break;
            case 4: o->serial_txd = (uint32_t)g.v; break;
            case 5: o->serial_baud = (uint32_t)g.v; break;
            case 7: o->serial_mode = (uint32_t)g.v; break;
            case 8: o->serial_override = g.v != 0; break;
            }
        }
    }
}

static void parse_channel(mtc_t *m, const pbf_t *in)
{
    pbr_t r, q;
    pbf_t f, g, s;
    uint32_t index = 0;
    bool have = false;
    pbr_init(&r, in->data, in->len);
    while (pbr_next(&r, &f) > 0) {
        if (f.field == 1) index = (uint32_t)f.v;
        else if (f.field == 2 && f.wt == PB_LEN) { s = f; have = true; }
    }
    if (index != 0) return; /* Meshboy uses the primary channel only */
    m->r.ch_name[0] = '\0';
    m->r.psk_len = 0;
    m->n_chan = 0;
    m->r.have_channel = true;
    if (!have) return;
    keep_raw(m, m->raw_chan, sizeof(m->raw_chan), &m->n_chan, &s);
    pbr_init(&q, s.data, s.len);
    while (pbr_next(&q, &g) > 0) {
        if (g.field == 2 && g.wt == PB_LEN && g.len <= 32) {
            memcpy(m->r.psk, g.data, g.len);
            m->r.psk_len = (uint8_t)g.len;
        } else if (g.field == 3 && g.wt == PB_LEN) {
            copy_str(m->r.ch_name, sizeof(m->r.ch_name), &g);
        }
    }
}

static void parse_packet(mtc_t *m, const pbf_t *in)
{
    mtc_packet_t p;
    pbr_t r, q;
    pbf_t f, g;
    bool decoded = false;
    memset(&p, 0, sizeof(p));
    pbr_init(&r, in->data, in->len);
    int rc;
    while ((rc = pbr_next(&r, &f)) > 0) {
        switch (f.field) {
        case 1: p.from = (uint32_t)f.v; break;
        case 2: p.to = (uint32_t)f.v; break;
        case 3: p.channel = (uint8_t)f.v; break;
        case 4:
            if (f.wt != PB_LEN) break;
            decoded = true;
            pbr_init(&q, f.data, f.len);
            while (pbr_next(&q, &g) > 0) {
                if (g.field == 1) p.portnum = (uint32_t)g.v;
                else if (g.field == 2 && g.wt == PB_LEN) { p.payload = g.data; p.len = g.len; }
                else if (g.field == 6) p.request_id = (uint32_t)g.v;
            }
            break;
        case 6: p.id = (uint32_t)f.v; break;
        case 7: p.rx_time = (uint32_t)f.v; break;
        case 8: p.snr = as_float(f.v); break;
        case 9: p.hop_limit = (uint8_t)f.v; break;
        case 12: p.rssi = (int32_t)(uint32_t)f.v; break;
        case 15: p.hop_start = (uint8_t)f.v; break;
        case 17: p.pki = f.v != 0; break;
        }
    }
    if (rc < 0 || !decoded) return;
    if (p.portnum == MT_PORT_ROUTING) {
        uint32_t err = 0;
        bool is_err = p.len == 0; /* an ACK may encode error_reason = NONE as nothing */
        pbr_init(&q, p.payload, p.len);
        while (pbr_next(&q, &g) > 0)
            if (g.field == 3) { err = (uint32_t)g.v; is_err = true; }
        if (is_err && p.request_id && m->io.on_routing)
            m->io.on_routing(m->ctx, p.request_id, p.from, err);
        return;
    }
    if (p.portnum == MT_PORT_ADMIN) return; /* replies to our own pings */
    if (p.from == 0 || p.from == m->r.node) return;
    if (m->io.on_packet) m->io.on_packet(m->ctx, &p);
}

static void sync_done(mtc_t *m, uint32_t now)
{
    m->syncs++;
    m->synced_once = true;
    m->t_ping = now;
    if (m->verify) {
        m->verify = false;
        m->apply_diff = mtc_diff(m, &m->want);
        m->apply = m->apply_diff ? MTC_AP_VERIFY_FAILED : MTC_AP_OK;
    }
    set_state(m, MTC_READY, now);
}

static void handle_frame(mtc_t *m, const uint8_t *data, size_t len, uint32_t now)
{
    pbr_t r, q;
    pbf_t f, g;
    int rc;
    pbr_init(&r, data, len);
    while ((rc = pbr_next(&r, &f)) > 0) {
        bool sub = f.wt == PB_LEN;
        switch (f.field) {
        case 2: if (sub && m->st != MTC_WAKE) parse_packet(m, &f); break;
        case 3:
            if (!sub) break;
            pbr_init(&q, f.data, f.len);
            while (pbr_next(&q, &g) > 0)
                if (g.field == 1) m->r.node = (uint32_t)g.v;
            break;
        case 4: if (sub) parse_node(m, &f); break;
        case 5: if (sub) parse_config(m, &f); break;
        case 7:
            if (m->st == MTC_SYNC && (uint32_t)f.v == m->nonce) sync_done(m, now);
            break;
        case 8: /* the radio restarted: our session there is gone */
            if (m->st != MTC_OFF) {
                if (m->st == MTC_APPLY) m->apply = MTC_AP_NO_ANSWER;
                m->verify = m->verify || m->st == MTC_REBOOT;
                mtc_start(m, now);
                return;
            }
            break;
        case 9: if (sub) parse_module_config(m, &f); break;
        case 10: if (sub) parse_channel(m, &f); break;
        case 11: { /* queueStatus */
            if (!sub) break;
            uint32_t id = 0;
            m->q_free = m->q_max = 0;
            pbr_init(&q, f.data, f.len);
            while (pbr_next(&q, &g) > 0) {
                if (g.field == 2) m->q_free = (uint8_t)g.v;
                else if (g.field == 3) m->q_max = (uint8_t)g.v;
                else if (g.field == 4) id = (uint32_t)g.v;
            }
            if (id && id == m->busy_id) m->busy_id = 0;
            if (id && id == m->step_id) m->step_wait = 0;
            break;
        }
        case 13:
            if (!sub) break;
            pbr_init(&q, f.data, f.len);
            while (pbr_next(&q, &g) > 0)
                if (g.field == 1 && g.wt == PB_LEN) copy_str(m->r.fw, sizeof(m->r.fw), &g);
            break;
        }
    }
    if (rc < 0) m->rx_bad++;
    else m->rx_frames++;
}

void mtc_rx(mtc_t *m, const uint8_t *data, size_t len, uint32_t now)
{
    if (m->st == MTC_OFF) return;
    m->rx_bytes += (uint32_t)len;
    for (size_t i = 0; i < len; i++) {
        uint8_t c = data[i];
        if (m->rxn == 0) {
            if (c == START1) m->rx[m->rxn++] = c;
            else m->rx_skipped++;
            continue;
        }
        if (m->rxn == 1) {
            if (c == START2) m->rx[m->rxn++] = c;
            else if (c != START1) { m->rxn = 0; m->rx_skipped += 2; }
            else m->rx_skipped++; /* 94 94 C3: the second 94 may be the start */
            continue;
        }
        m->rx[m->rxn++] = c;
        if (m->rxn < 4) continue;
        size_t n = ((size_t)m->rx[2] << 8) | m->rx[3];
        if (n > MTC_FRAME_MAX) { /* damaged header */
            m->rx_bad++;
            m->rxn = 0;
            continue;
        }
        if (m->rxn == n + 4) {
            m->rxn = 0;
            m->t_last_rx = now;
            m->pinged = false;
            handle_frame(m, m->rx + 4, n, now);
        }
    }
}

/* ------------------------------------------------------ settings writer */
uint8_t mtc_diff(const mtc_t *m, const mtc_want_t *w)
{
    const mtc_radio_t *r = &m->r;
    uint8_t d = 0;
    if ((w->long_name[0] && strcmp(w->long_name, r->long_name)) ||
        (w->short_name[0] && strcmp(w->short_name, r->short_name)))
        d |= MTC_D_OWNER;
    if (r->region != w->region || !r->use_preset || r->preset != w->preset || r->channel_num != 0 ||
        !r->tx_enabled || r->override_freq || r->hop_limit != w->hop_limit)
        d |= MTC_D_LORA;
    if (r->role != w->role) d |= MTC_D_DEVICE;
    if (strcmp(w->ch_name, r->ch_name) ||
        (w->set_psk && (r->psk_len != 32 || memcmp(w->psk, r->psk, 32))))
        d |= MTC_D_CHANNEL;
    return d;
}

mtc_apply_t mtc_apply_settings(mtc_t *m, uint32_t now, const mtc_want_t *w)
{
    if (m->st != MTC_READY || m->raw_bad || !m->r.have_lora || !m->r.have_device ||
        !m->r.have_channel)
        return m->apply = MTC_AP_NOT_READY;
    if (m->r.managed) return m->apply = MTC_AP_MANAGED;
    m->want = *w;
    uint8_t d = mtc_diff(m, w);
    if (!d) return m->apply = MTC_AP_ALREADY;
    m->steps = (uint8_t)((1u << S_BEGIN) | (1u << S_COMMIT) | ((d & MTC_D_OWNER) ? 1u << S_OWNER : 0) |
                         ((d & MTC_D_LORA) ? 1u << S_LORA : 0) |
                         ((d & MTC_D_DEVICE) ? 1u << S_DEVICE : 0) |
                         ((d & MTC_D_CHANNEL) ? 1u << S_CHANNEL : 0));
    m->step_wait = 0;
    m->step_tries = 0;
    m->step_id = 0;
    m->apply_diff = d;
    m->apply = MTC_AP_RUNNING;
    set_state(m, MTC_APPLY, now);
    return m->apply;
}

static size_t build_step(const mtc_t *m, int step, uint8_t *out, size_t cap)
{
    static uint8_t a[192], b[192];
    pbw_t s, c, w;
    const mtc_want_t *k = &m->want;
    bool ok = true;
    pbw_init(&w, out, cap);
    pbw_init(&s, a, sizeof(a));
    pbw_init(&c, b, sizeof(b));
    switch (step) {
    case S_BEGIN: pbw_varint(&w, A_BEGIN, 1); break;
    case S_COMMIT: pbw_varint(&w, A_COMMIT, 1); break;
    case S_OWNER:
        if (k->long_name[0]) pbw_bytes(&s, 2, k->long_name, strlen(k->long_name));
        if (k->short_name[0]) pbw_bytes(&s, 3, k->short_name, strlen(k->short_name));
        pbw_bytes(&w, A_SET_OWNER, a, s.len);
        break;
    case S_LORA: {
        static const uint8_t drop[] = {1, 2, 7, 8, 9, 11, 14};
        ok = pbw_copy_except(&s, m->raw_lora, m->n_lora, drop, sizeof(drop));
        pbw_varint(&s, 1, 1);
        if (k->preset) pbw_varint(&s, 2, k->preset);
        pbw_varint(&s, 7, k->region);
        pbw_varint(&s, 8, k->hop_limit);
        pbw_varint(&s, 9, 1);
        pbw_bytes(&c, 6, a, s.len);
        pbw_bytes(&w, A_SET_CONFIG, b, c.len);
        break;
    }
    case S_DEVICE: {
        static const uint8_t drop[] = {1};
        ok = pbw_copy_except(&s, m->raw_dev, m->n_dev, drop, sizeof(drop));
        if (k->role) pbw_varint(&s, 1, k->role);
        pbw_bytes(&c, 1, a, s.len);
        pbw_bytes(&w, A_SET_CONFIG, b, c.len);
        break;
    }
    case S_CHANNEL: {
        static const uint8_t drop_all[] = {2, 3}, drop_name[] = {3};
        ok = k->set_psk ? pbw_copy_except(&s, m->raw_chan, m->n_chan, drop_all, 2)
                        : pbw_copy_except(&s, m->raw_chan, m->n_chan, drop_name, 1);
        if (k->set_psk) pbw_bytes(&s, 2, k->psk, 32);
        if (k->ch_name[0]) pbw_bytes(&s, 3, k->ch_name, strlen(k->ch_name));
        pbw_bytes(&c, 2, a, s.len); /* index 0 is the default and is left out */
        pbw_varint(&c, 3, 1);       /* PRIMARY */
        pbw_bytes(&w, A_SET_CHANNEL, b, c.len);
        break;
    }
    }
    return (!ok || s.err || c.err || w.err) ? 0 : w.len;
}

static void apply_tick(mtc_t *m, uint32_t now)
{
    static uint8_t msg[208];
    if (m->step_wait) {
        if (since(now, m->t_busy) < BUSY_MS) return;
        if (++m->step_tries >= STEP_TRIES) {
            m->apply = MTC_AP_NO_ANSWER;
            mtc_start(m, now);
            return;
        }
        m->step_wait = 0; /* same step again */
    } else if (m->step_id) { /* previous step confirmed */
        for (int i = 0; i < S_COUNT; i++)
            if (m->steps & (1u << i)) {
                m->steps &= (uint8_t)~(1u << i);
                if (i == S_COMMIT) {
                    m->step_id = 0;
                    m->verify = true;
                    set_state(m, MTC_REBOOT, now);
                    return;
                }
                break;
            }
        m->step_id = 0;
        m->step_tries = 0;
    }
    for (int i = 0; i < S_COUNT; i++) {
        if (!(m->steps & (1u << i))) continue;
        size_t n = build_step(m, i, msg, sizeof(msg));
        m->step_id = n ? send_admin(m, now, msg, n, false) : 0;
        if (!m->step_id) {
            m->apply = MTC_AP_NO_ANSWER;
            set_state(m, MTC_READY, now);
            return;
        }
        m->step_wait = 1;
        return;
    }
}

void mtc_tick(mtc_t *m, uint32_t now)
{
    switch (m->st) {
    case MTC_OFF:
        break;
    case MTC_WAKE:
        if (since(now, m->t_state) >= WAKE_MS) {
            m->raw_bad = false;
            m->rxn = 0;
            m->r.have_lora = m->r.have_device = m->r.have_channel = m->r.have_owner = false;
            want_config(m, now);
            m->t_last_rx = now;
            set_state(m, MTC_SYNC, now);
        }
        break;
    case MTC_SYNC:
        if (since(now, m->t_last_rx) > SYNC_SILENCE_MS || since(now, m->t_state) > SYNC_MAX_MS)
            mtc_start(m, now);
        break;
    case MTC_READY:
        if (m->busy_id && since(now, m->t_busy) > BUSY_MS) m->busy_id = 0;
        if (m->pinged) {
            if (since(now, m->t_ping) > PING_REPLY_MS) {
                m->lost++;
                mtc_start(m, now);
            }
        } else if (since(now, m->t_last_tx) > PING_MS && mtc_can_send(m)) {
            uint8_t a[4];
            pbw_t w;
            pbw_init(&w, a, sizeof(a));
            pbw_varint(&w, A_GET_METADATA, 1);
            send_admin(m, now, a, w.len, true);
            m->pinged = true;
            m->t_ping = now;
        }
        break;
    case MTC_APPLY:
        apply_tick(m, now);
        break;
    case MTC_REBOOT: /* normally left through FromRadio.rebooted */
        if (since(now, m->t_state) > REBOOT_MS) mtc_start(m, now);
        break;
    }
}
