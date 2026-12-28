#include "mbproto.h"
#include <string.h>
#include "core/utf8.h"

size_t mbp_encode(const mbp_msg_t *m, uint8_t *out, size_t cap)
{
    size_t nf = strlen(m->from), nt = strlen(m->to), n = 13 + nf + nt + m->body_len;
    if (nf > MBP_NICK_MAX || nt > MBP_NICK_MAX || n > cap || n > MBP_MAX) return 0;
    out[0] = 'M';
    out[1] = 'B';
    out[2] = MBP_VERSION;
    out[3] = m->type;
    out[4] = m->flags;
    wr16(out + 5, m->id);
    wr32(out + 7, m->time);
    uint8_t *p = out + 11;
    *p++ = (uint8_t)nf;
    memcpy(p, m->from, nf);
    p += nf;
    *p++ = (uint8_t)nt;
    memcpy(p, m->to, nt);
    p += nt;
    if (m->body_len) memcpy(p, m->body, m->body_len);
    return n;
}

static bool get_nick(const uint8_t **p, const uint8_t *end, char *out)
{
    if (*p >= end) return false;
    size_t n = *(*p)++;
    if (n > MBP_NICK_MAX || (size_t)(end - *p) < n) return false;
    memcpy(out, *p, n);
    out[n] = '\0';
    *p += n;
    return n == 0 || mbp_nick_ok(out);
}

mbp_dec_t mbp_decode(const uint8_t *in, size_t len, mbp_msg_t *m)
{
    memset(m, 0, sizeof(*m));
    if (len < 3 || in[0] != 'M' || in[1] != 'B') return MBP_NOT_OURS;
    if (in[2] != MBP_VERSION) return MBP_OTHER_VERSION;
    if (len < 13) return MBP_DAMAGED;
    m->type = in[3];
    m->flags = in[4];
    m->id = rd16(in + 5);
    m->time = rd32(in + 7);
    const uint8_t *p = in + 11, *end = in + len;
    if (!get_nick(&p, end, m->from) || !m->from[0] || !get_nick(&p, end, m->to)) return MBP_DAMAGED;
    m->body = p;
    m->body_len = (size_t)(end - p);
    return MBP_OK;
}

bool mbp_needs_ack(uint8_t type)
{
    return type != MBP_ACK && type != MBP_HELLO;
}

const char *mbp_reason_name(uint8_t r)
{
    switch (r) {
    case MBR_DECLINED: return "declined";
    case MBR_BUSY: return "busy with another game";
    case MBR_TAKEN: return "someone else was faster";
    case MBR_UNSUPPORTED: return "does not have this game";
    case MBR_CANCELLED: return "invitation withdrawn";
    case MBR_RESIGN: return "resigned";
    case MBR_FINISHED: return "game finished";
    case MBR_DRAW: return "draw";
    case MBR_TIMEOUT: return "no answer";
    case MBR_DESYNC: return "boards differ";
    case MBR_NO_SESSION: return "game was lost after a restart";
    default: return "closed";
    }
}

bool mbp_nick_ok(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n > MBP_NICK_MAX || !utf8_validate(s, n)) return false;
    if (s[0] == ' ' || s[n - 1] == ' ') return false;
    for (size_t i = 0; i < n; i++)
        if ((uint8_t)s[i] < 0x20 || s[i] == 0x7F) return false;
    return true;
}
