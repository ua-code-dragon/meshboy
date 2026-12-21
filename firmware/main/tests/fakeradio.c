#include "fakeradio.h"
#include <string.h>
#include "core/pbuf.h"

static uint32_t rnd(fr_air_t *a)
{
    a->rng ^= a->rng << 13; a->rng ^= a->rng >> 17; a->rng ^= a->rng << 5;
    return a->rng;
}

void fr_air_init(fr_air_t *a, uint32_t seed)
{
    memset(a, 0, sizeof(*a));
    a->rng = seed | 1u;
}

void fr_init(fradio_t *r, fr_air_t *a, uint32_t node, const char *lname,
             void (*deliver)(void *ctx, const uint8_t *d, size_t n), void *ctx)
{
    memset(r, 0, sizeof(*r));
    r->node = node;
    strcpy(r->lname, lname);
    strcpy(r->sname, "MT");
    r->deliver = deliver;
    r->ctx = ctx;
    r->air = a;
    r->idx = a->n;
    a->r[a->n++] = r;
    r->powered = r->serial_on = true;
    pbw_t w;
    /* factory state: region unset, default key, plus fields the client does not know */
    pbw_init(&w, r->lora, sizeof(r->lora));
    pbw_varint(&w, 1, 1);
    pbw_varint(&w, 8, 3);
    pbw_varint(&w, 9, 1);
    pbw_varint(&w, 13, 1);
    pbw_varint(&w, 104, 1);
    r->nlora = w.len;
    pbw_init(&w, r->dev, sizeof(r->dev));
    pbw_varint(&w, 7, 10800);
    pbw_bytes(&w, 11, "EET-2EEST,M3.5.0/3,M10.5.0/4", 28);
    r->ndev = w.len;
    pbw_init(&w, r->chan, sizeof(r->chan));
    pbw_bytes(&w, 2, "\x01", 1);
    uint8_t ms[4];
    pbw_t q;
    pbw_init(&q, ms, sizeof(ms));
    pbw_varint(&q, 1, 13);
    pbw_bytes(&w, 7, ms, q.len);
    r->nchan = w.len;
}

static void emit(fradio_t *r, uint32_t field, const uint8_t *d, size_t n)
{
    uint8_t b[600];
    pbw_t w;
    if (!r->powered || !r->serial_on) return;
    pbw_init(&w, b + 4, sizeof(b) - 4);
    pbw_varint(&w, 1, 7); /* FromRadio.id */
    pbw_bytes(&w, field, d, n);
    b[0] = 0x94; b[1] = 0xC3;
    b[2] = (uint8_t)(w.len >> 8); b[3] = (uint8_t)w.len;
    r->deliver(r->ctx, b, w.len + 4);
}

static void emit_varint(fradio_t *r, uint32_t field, uint32_t v)
{
    uint8_t b[20];
    pbw_t w;
    if (!r->powered || !r->serial_on) return;
    pbw_init(&w, b + 4, 16);
    pbw_varint(&w, field, v);
    b[0] = 0x94; b[1] = 0xC3; b[2] = 0; b[3] = (uint8_t)w.len;
    r->deliver(r->ctx, b, w.len + 4);
}

static void emit_packet(fradio_t *r, uint32_t from, uint32_t to, uint32_t id, uint32_t port,
                        const uint8_t *d, size_t n, uint32_t req)
{
    uint8_t db[300], pb[400];
    pbw_t dw, p;
    if (!r->session) return; /* the real one queues up to 32 packets; not needed here */
    pbw_init(&dw, db, sizeof(db));
    pbw_varint(&dw, 1, port);
    pbw_bytes(&dw, 2, d, n);
    if (req) pbw_fixed32(&dw, 6, req);
    pbw_init(&p, pb, sizeof(pb));
    pbw_fixed32(&p, 1, from);
    pbw_fixed32(&p, 2, to);
    pbw_bytes(&p, 4, db, dw.len);
    pbw_fixed32(&p, 6, id);
    if (r->air->unix_time) pbw_fixed32(&p, 7, r->air->unix_time + r->now / 1000u);
    pbw_fixed32(&p, 8, 0x40C00000u); /* snr 6.0 */
    pbw_varint(&p, 9, 3);
    pbw_varint(&p, 12, (uint64_t)(int64_t)-71);
    pbw_varint(&p, 15, 3);
    emit(r, 2, pb, p.len);
}

static void emit_routing(fradio_t *r, uint32_t from, uint32_t req, uint32_t err)
{
    uint8_t b[8];
    pbw_t w;
    pbw_init(&w, b, sizeof(b));
    pbw_varint(&w, 3, err); /* oneof member: present even when it is NONE */
    emit_packet(r, from, r->node, rnd(r->air), 5, b, w.len, req);
}

static void emit_user(fradio_t *r, const fradio_t *who)
{
    uint8_t u[128], n[160], key[32];
    pbw_t w, v;
    memset(key, (int)who->node, sizeof(key));
    pbw_init(&w, u, sizeof(u));
    pbw_bytes(&w, 2, who->lname, strlen(who->lname));
    pbw_bytes(&w, 3, who->sname, strlen(who->sname));
    pbw_bytes(&w, 8, key, 32);
    pbw_init(&v, n, sizeof(n));
    pbw_varint(&v, 1, who->node);
    pbw_bytes(&v, 2, u, w.len);
    emit(r, 4, n, v.len);
}

static void sync(fradio_t *r, uint32_t nonce)
{
    uint8_t b[200], c[200];
    pbw_t w, v;
    r->session = true;
    pbw_init(&w, b, sizeof(b));
    pbw_varint(&w, 1, r->node);
    emit(r, 3, b, w.len);
    emit_user(r, r);
    pbw_init(&w, b, sizeof(b));
    pbw_bytes(&w, 1, "2.6.5.0d800b7", 13);
    emit(r, 13, b, w.len);
    for (int i = 0; i < 8; i++) {
        pbw_init(&w, b, sizeof(b));
        if (i) pbw_varint(&w, 1, (uint64_t)i);
        pbw_bytes(&w, 2, r->chan, i ? 0 : r->nchan);
        if (!i) pbw_varint(&w, 3, 1);
        emit(r, 10, b, w.len);
    }
    pbw_init(&w, b, sizeof(b)); pbw_bytes(&w, 1, r->dev, r->ndev); emit(r, 5, b, w.len);
    pbw_init(&w, b, sizeof(b)); pbw_bytes(&w, 6, r->lora, r->nlora); emit(r, 5, b, w.len);
    pbw_init(&v, c, sizeof(c));
    uint8_t secret[32];
    memset(secret, 0xEE, 32);
    pbw_bytes(&v, 2, secret, 32);
    if (r->managed) pbw_varint(&v, 4, 1);
    pbw_init(&w, b, sizeof(b)); pbw_bytes(&w, 8, c, v.len); emit(r, 5, b, w.len);
    pbw_init(&v, c, sizeof(c));
    pbw_varint(&v, 1, 1); pbw_varint(&v, 3, 18); pbw_varint(&v, 4, 8); pbw_varint(&v, 5, 11);
    pbw_varint(&v, 7, 2);
    pbw_init(&w, b, sizeof(b)); pbw_bytes(&w, 2, c, v.len); emit(r, 9, b, w.len);
    for (int i = 0; i < r->air->n; i++)
        if (r->air->r[i] != r) emit_user(r, r->air->r[i]);
    emit_varint(r, 7, nonce);
}

static void copy(uint8_t *dst, size_t *n, size_t cap, const pbf_t *f)
{
    if (f->len > cap) return;
    memcpy(dst, f->data, f->len);
    *n = f->len;
}

static void admin(fradio_t *r, const uint8_t *d, size_t n, uint32_t id, bool want_resp)
{
    pbr_t a, b;
    pbf_t f, g;
    r->admin_rx++;
    pbr_init(&a, d, n);
    while (pbr_next(&a, &f) > 0) {
        if (f.wt == PB_LEN) pbr_init(&b, f.data, f.len);
        switch (f.field) {
        case 12:
            if (want_resp) emit_packet(r, r->node, r->node, rnd(r->air), 6, (const uint8_t *)"\x6A\x00", 2, id);
            break;
        case 32:
            if (r->managed) break;
            while (pbr_next(&b, &g) > 0) {
                if (g.field == 2) { memcpy(r->lname, g.data, g.len); r->lname[g.len] = 0; }
                if (g.field == 3) { memcpy(r->sname, g.data, g.len); r->sname[g.len] = 0; }
            }
            break;
        case 33: {
            uint32_t idx = 0;
            while (pbr_next(&b, &g) > 0) {
                if (g.field == 1) idx = (uint32_t)g.v;
                if (g.field == 2 && idx == 0) copy(r->chan, &r->nchan, sizeof(r->chan), &g);
            }
            break;
        }
        case 34:
            while (pbr_next(&b, &g) > 0) {
                if (g.field == 1) copy(r->dev, &r->ndev, sizeof(r->dev), &g);
                if (g.field == 6) copy(r->lora, &r->nlora, sizeof(r->lora), &g);
            }
            break;
        case 43: r->air->unix_time = (uint32_t)f.v; break;
        case 64: r->in_edit = true; break;
        case 65:
            r->in_edit = false;
            r->commits++;
            r->reboot_at = r->now + 7000;
            break;
        }
    }
}

static bool s_fly_ack; /* want_ack of the packet being put on the air */
static void fly(fr_air_t *a, uint32_t at, int dst, uint32_t from, uint32_t to, uint32_t id,
                uint32_t port, const uint8_t *d, size_t n, bool routing, uint32_t req, uint8_t err)
{
    for (int i = 0; i < FR_AIR; i++) {
        fr_flight_t *f = &a->f[i];
        if (f->used) continue;
        memset(f, 0, sizeof(*f));
        f->used = true;
        f->want_ack = s_fly_ack && !routing;
        f->at = at; f->dst = (uint8_t)dst; f->from = from; f->to = to; f->id = id; f->port = port;
        f->routing = routing; f->req = req; f->err = err;
        if (n) memcpy(f->data, d, n);
        f->len = n;
        return;
    }
}

static void transmit(fradio_t *r, uint32_t to, uint32_t id, uint32_t port, const uint8_t *d, size_t n,
                     bool want_ack)
{
    fr_air_t *a = r->air;
    bool all = to == 0xFFFFFFFFu, heard = false;
    uint32_t now = r->now;
    if (a->duty_limit) {
        fly(a, now + 50, r->idx, r->node, r->node, 0, 5, NULL, 0, true, id, 9);
        return;
    }
    if (!all && a->pki_unknown) {
        fly(a, now + 2000, r->idx, to, r->node, 0, 5, NULL, 0, true, id, 35);
        return;
    }
    a->sent++;
    s_fly_ack = want_ack && !all;
    if (a->close_loss && (int32_t)(r->t_receipt - now) > 0) {
        a->lost++;
        if (!want_ack) return;  /* gone; with want_ack the radio repeats it 7 s later */
        now += 7000;
    }
    bool lose = a->drop_confirm > 0 && port == 256 && n > 3 && d[3] == 2;
    if (lose) { a->drop_confirm--; a->lost++; return; }
    for (int i = 0; i < a->n; i++) {
        fradio_t *o = a->r[i];
        if (o == r || !o->powered || (!all && o->node != to)) continue;
        if ((int)(rnd(a) % 100) < a->loss_pct) { a->lost++; continue; }
        uint32_t dt = 600 + rnd(a) % 2500;
        fly(a, now + dt, i, r->node, to, id, port, d, n, false, 0, 0);
        if ((int)(rnd(a) % 100) < a->dup_pct)
            fly(a, now + dt + 500 + rnd(a) % 4000, i, r->node, to, id, port, d, n, false, 0, 0);
        heard = true;
        if (want_ack && (all || (int)(rnd(a) % 100) >= a->loss_pct)) {
            fly(a, now + dt + 700, r->idx, all ? r->node : to, r->node, 0, 5, NULL, 0, true, id, 0);
            want_ack = false;
        }
    }
    if (want_ack && !heard) fly(a, now + 15000, r->idx, r->node, r->node, 0, 5, NULL, 0, true, id, 5);
}

static void to_radio(fradio_t *r, const uint8_t *d, size_t n)
{
    pbr_t a, b, c;
    pbf_t f, g, h;
    pbr_init(&a, d, n);
    int rc;
    while ((rc = pbr_next(&a, &f)) > 0) {
        if (f.field == 3) sync(r, (uint32_t)f.v);
        if (f.field != 1 || f.wt != PB_LEN) continue;
        uint32_t to = 0, id = 0, port = 0;
        const uint8_t *pl = NULL;
        size_t pn = 0;
        bool ack = false, resp = false;
        pbr_init(&b, f.data, f.len);
        while (pbr_next(&b, &g) > 0) {
            if (g.field == 2) to = (uint32_t)g.v;
            if (g.field == 6) id = (uint32_t)g.v;
            if (g.field == 10) ack = g.v != 0;
            if (g.field != 4) continue;
            pbr_init(&c, g.data, g.len);
            while (pbr_next(&c, &h) > 0) {
                if (h.field == 1) port = (uint32_t)h.v;
                if (h.field == 2) { pl = h.data; pn = h.len; }
                if (h.field == 3) resp = h.v != 0;
            }
        }
        if (!id || pn > 233) { r->bad_rx++; continue; }
        if (to == r->node && port == 6) admin(r, pl, pn, id, resp);
        else transmit(r, to, id, port, pl, pn, ack);
        uint8_t q[16];
        pbw_t w;
        pbw_init(&w, q, sizeof(q));
        pbw_varint(&w, 2, 15); pbw_varint(&w, 3, 16); pbw_varint(&w, 4, id);
        emit(r, 11, q, w.len);
    }
    if (rc < 0) r->bad_rx++;
}

void fr_write(fradio_t *r, const uint8_t *d, size_t n)
{
    if (!r->powered || !r->serial_on) return;
    for (size_t i = 0; i < n; i++) {
        if (r->nuart < sizeof(r->uart)) r->uart[r->nuart++] = d[i];
        else r->overflow++; /* the real buffer loses bytes in the same way */
    }
}

static void poll_uart(fradio_t *r, uint32_t now)
{
    bool recent = now - r->t_last_rx < 2000;
    if (now - r->t_poll < (recent ? 5u : 250u)) return;
    r->t_poll = now;
    if (!r->nuart) return;
    r->t_last_rx = now;
    size_t n = r->nuart;
    uint8_t in[256];
    memcpy(in, r->uart, n);
    r->nuart = 0;
    for (size_t i = 0; i < n; i++) {
        size_t p = r->rxn;
        r->rx[r->rxn++] = in[i];
        if (p == 0) { if (in[i] != 0x94) r->rxn = 0; }
        else if (p == 1) { if (in[i] != 0xC3) r->rxn = 0; }
        else if (p >= 3) {
            size_t len = ((size_t)r->rx[2] << 8) | r->rx[3];
            if (p == 3 && len > 512) r->rxn = 0;
            else if (p + 1 >= len + 4) { r->rxn = 0; to_radio(r, r->rx + 4, len); }
        }
    }
}

void fr_power(fradio_t *r, bool on)
{
    r->powered = on;
    r->session = false;
    r->nuart = r->rxn = 0;
    r->reboot_at = 0;
}

void fr_inject(fradio_t *r, uint32_t from, uint32_t to, uint32_t port, const uint8_t *d, size_t n)
{
    emit_packet(r, from, to, rnd(r->air), port, d, n, 0);
}

void fr_tick(fr_air_t *a, uint32_t now)
{
    for (int i = 0; i < a->n; i++) {
        fradio_t *r = a->r[i];
        r->now = now;
        if (r->reboot_at && (int32_t)(now - r->reboot_at) >= 0) {
            fr_power(r, false);
            r->reboots++;
            r->boot_at = now + 4000;
        }
        if (!r->powered && r->boot_at && (int32_t)(now - r->boot_at) >= 0) {
            r->powered = true;
            r->boot_at = 0;
            r->deliver(r->ctx, (const uint8_t *)"\x00\xFFnoise\x94", 8); /* floating TX line */
            emit_varint(r, 8, 1);
        }
        if (r->powered) poll_uart(r, now);
    }
    for (int i = 0; i < FR_AIR; i++) {
        fr_flight_t *f = &a->f[i];
        if (!f->used || (int32_t)(now - f->at) < 0) continue;
        fradio_t *r = a->r[f->dst];
        f->used = false;
        if (!r->powered) continue;
        if (f->routing) emit_routing(r, f->from, f->req, f->err);
        else {
            if (f->want_ack) r->t_receipt = now + 900;
            emit_packet(r, f->from, f->to, f->id, f->port, f->data, f->len, 0);
        }
    }
}
