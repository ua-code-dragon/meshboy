#include "chatlog.h"
#include <string.h>
#include "core/utf8.h"

void chat_init(chatlog_t *c)
{
    memset(c, 0, sizeof(*c));
}

chat_msg_t *chat_add(chatlog_t *c)
{
    chat_msg_t *m = &c->m[c->last % CHAT_MAX];
    memset(m, 0, sizeof(*m));
    m->serial = ++c->last;
    c->gen++;
    return m;
}

chat_msg_t *chat_get(chatlog_t *c, uint32_t serial)
{
    if (serial == 0) return NULL;
    chat_msg_t *m = &c->m[(serial - 1) % CHAT_MAX];
    return m->serial == serial ? m : NULL;
}

uint32_t chat_first(const chatlog_t *c)
{
    if (c->last == 0) return 0;
    return c->last > CHAT_MAX ? c->last - CHAT_MAX + 1 : 1;
}

void chat_set_status(chatlog_t *c, uint32_t serial, chat_status_t st, uint8_t err)
{
    chat_msg_t *m = chat_get(c, serial);
    if (m && (m->status != st || m->err != err)) {
        m->status = (uint8_t)st;
        m->err = err;
        c->gen++;
    }
}

void chat_set_text(chat_msg_t *m, const char *s, size_t len)
{
    size_t o = 0, i = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) { /* broken byte */
            if (o + 1 > MBP_TEXT_MAX) break;
            m->text[o++] = '?';
            i++;
            continue;
        }
        if (o + (size_t)n > MBP_TEXT_MAX) break;
        if (cp < 0x20 || cp == 0x7F) m->text[o++] = ' ';
        else {
            memcpy(m->text + o, s + i, (size_t)n);
            o += (size_t)n;
        }
        i += (size_t)n;
    }
    m->text[o] = '\0';
}

int text_wrap(const char *s, int cols, int (*width)(uint32_t cp), uint16_t *starts, int max)
{
    size_t len = strlen(s), i = 0, line = 0, brk = 0;
    int w = 0, n = 0, w_brk = 0;
    if (max < 1) return 0;
    starts[n++] = 0;
    while (i < len) {
        uint32_t cp;
        int k = utf8_decode(s + i, len - i, &cp);
        if (k < 0) { k = 1; cp = '?'; }
        int cw = width(cp);
        if (w + cw > cols && i > line) {
            if (n >= max) return n;
            if (cp == ' ') { /* the space itself ends the line */
                i += (size_t)k;
                line = i;
                w = 0;
            } else if (brk > line) {
                line = brk;
                w -= w_brk;
            } else {
                line = i;
                w = 0;
            }
            starts[n++] = (uint16_t)line;
            brk = line;
            w_brk = 0;
            continue;
        }
        w += cw;
        i += (size_t)k;
        if (cp == ' ') {
            brk = i;
            w_brk = w;
        }
    }
    return n;
}
