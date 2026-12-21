/* Shared library for test_protobuf.py: the firmware's communicator with plain
 * C entry points, driven from Python in simulated time. */
#include <string.h>
#include "core/comm.h"
#include "core/settings.h"

#define N 2
static comm_t s_c[N];
static uint8_t s_tx[N][4096];
static size_t s_ntx[N];

static void out(void *ctx, const uint8_t *d, size_t n)
{
    int i = (int)((comm_t *)ctx - s_c);
    if (s_ntx[i] + n <= sizeof(s_tx[i])) {
        memcpy(s_tx[i] + s_ntx[i], d, n);
        s_ntx[i] += n;
    }
}

unsigned ck_core(void);
unsigned ck_core(void) { return 0; }
void br_init(int i, const char *nick, uint32_t now);
void br_init(int i, const char *nick, uint32_t now)
{
    s_ntx[i] = 0;
    comm_init(&s_c[i], out, NULL, 1000u + (uint32_t)i);
    comm_set_nick(&s_c[i], nick);
    mtc_start(&s_c[i].mt, now);
}
void br_rx(int i, const uint8_t *d, int n, uint32_t now);
void br_rx(int i, const uint8_t *d, int n, uint32_t now) { comm_rx(&s_c[i], d, (size_t)n, now); }
void br_tick(int i, uint32_t now);
void br_tick(int i, uint32_t now) { comm_tick(&s_c[i], now); }
int br_tx(int i, uint8_t *d, int cap);
int br_tx(int i, uint8_t *d, int cap)
{
    int n = (int)s_ntx[i] < cap ? (int)s_ntx[i] : cap;
    memcpy(d, s_tx[i], (size_t)n);
    s_ntx[i] = 0;
    return n;
}
int br_state(int i);
int br_state(int i) { return s_c[i].mt.st; }
int br_apply_result(int i);
int br_apply_result(int i) { return s_c[i].mt.apply; }
uint32_t br_bad(int i);
uint32_t br_bad(int i) { return s_c[i].mt.rx_bad + s_c[i].mt.rx_skipped; }
uint32_t br_chat(int i, uint32_t node, const char *t, uint32_t now);
uint32_t br_chat(int i, uint32_t node, const char *t, uint32_t now) { return comm_chat(&s_c[i], node, t, now); }
int br_chat_status(int i, uint32_t serial);
int br_chat_status(int i, uint32_t serial)
{
    chat_msg_t *m = chat_get(&s_c[i].chat, serial);
    return m ? m->status : -1;
}
const char *br_last_text(int i);
const char *br_last_text(int i)
{
    chat_msg_t *m = chat_get(&s_c[i].chat, s_c[i].chat.last);
    return m ? m->text : "";
}
const char *br_peer(int i, uint32_t node);
const char *br_peer(int i, uint32_t node)
{
    peer_t *p = roster_find(&s_c[i].peers, node);
    return p ? p->nick : "";
}
int br_radio(int i, char *fw, char *ch, uint32_t *region, uint32_t *node);
int br_radio(int i, char *fw, char *ch, uint32_t *region, uint32_t *node)
{
    const mtc_radio_t *r = &s_c[i].mt.r;
    strcpy(fw, r->fw);
    strcpy(ch, r->ch_name);
    *region = r->region;
    *node = r->node;
    return r->psk_len;
}
int br_apply(int i, const char *nick, const char *channel, const char *phrase, uint32_t now);
int br_apply(int i, const char *nick, const char *channel, const char *phrase, uint32_t now)
{
    mb_settings_t s;
    mtc_want_t w;
    mbs_default(&s, "0000");
    strcpy(s.nick, nick);
    strcpy(s.ch_name, channel);
    if (phrase) mbs_key_from_passphrase(&s, phrase);
    mbs_want(&s, &w);
    return mtc_apply_settings(&s_c[i].mt, now, &w);
}
int br_set_time(int i, uint32_t t, uint32_t now);
int br_set_time(int i, uint32_t t, uint32_t now) { return mtc_set_time(&s_c[i].mt, now, t); }
uint32_t br_unix(int i, uint32_t now);
uint32_t br_unix(int i, uint32_t now) { return comm_unix(&s_c[i], now); }
