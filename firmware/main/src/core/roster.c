#include "roster.h"
#include <stdio.h>
#include <string.h>

void roster_init(roster_t *r)
{
    memset(r, 0, sizeof(*r));
}

peer_t *roster_find(roster_t *r, uint32_t node)
{
    for (int i = 0; i < r->n; i++)
        if (r->p[i].node == node) return &r->p[i];
    return NULL;
}

/* Which of two entries should go first when there is no room? */
static bool less_useful(const peer_t *a, const peer_t *b)
{
    if (a->heard != b->heard) return !a->heard;
    return a->heard ? (int32_t)(a->last_ms - b->last_ms) < 0 : a->radio_heard < b->radio_heard;
}

static peer_t *add(roster_t *r, uint32_t node)
{
    peer_t *p;
    if (r->n < ROSTER_MAX) {
        p = &r->p[r->n++];
    } else {
        p = &r->p[0];
        for (int i = 1; i < r->n; i++)
            if (less_useful(&r->p[i], p)) p = &r->p[i];
    }
    memset(p, 0, sizeof(*p));
    p->node = node;
    snprintf(p->nick, sizeof(p->nick), "!%08lx", (unsigned long)node);
    r->gen++;
    return p;
}

peer_t *roster_touch(roster_t *r, uint32_t node, uint32_t now)
{
    peer_t *p = roster_find(r, node);
    if (!p) p = add(r, node);
    p->last_ms = now;
    p->heard = true;
    if (p->msgs < 0xFFFF) p->msgs++;
    r->gen++;
    return p;
}

void roster_set_nick(roster_t *r, peer_t *p, const char *nick)
{
    size_t n = strlen(nick);
    if (n > MBP_NICK_MAX) {
        n = MBP_NICK_MAX;
        while (n && ((uint8_t)nick[n] & 0xC0) == 0x80) n--;
    }
    if (n == 0 || (strlen(p->nick) == n && !memcmp(p->nick, nick, n))) return;
    memcpy(p->nick, nick, n);
    p->nick[n] = '\0';
    r->gen++;
}

void roster_known(roster_t *r, uint32_t node, const char *name, uint32_t radio_heard)
{
    peer_t *p = roster_find(r, node);
    if (!p) {
        if (r->n >= ROSTER_MAX) { /* only in place of a silent node heard earlier */
            const peer_t *worst = &r->p[0];
            for (int i = 1; i < r->n; i++)
                if (less_useful(&r->p[i], worst)) worst = &r->p[i];
            if (worst->heard || worst->radio_heard >= radio_heard) return;
        }
        p = add(r, node);
    }
    p->radio_heard = radio_heard;
    if (!p->meshboy && name[0]) roster_set_nick(r, p, name);
}

int roster_sorted(const roster_t *r, uint8_t idx[ROSTER_MAX])
{
    for (int i = 0; i < r->n; i++) {
        int j = i;
        const peer_t *a = &r->p[i];
        for (; j > 0; j--) {
            const peer_t *b = &r->p[idx[j - 1]];
            bool before = a->heard != b->heard ? a->heard
                          : a->heard ? (int32_t)(a->last_ms - b->last_ms) > 0
                                     : a->radio_heard > b->radio_heard;
            if (!before) break;
            idx[j] = idx[j - 1];
        }
        idx[j] = (uint8_t)i;
    }
    return r->n;
}

void roster_label(const roster_t *r, uint32_t node, char *out, size_t cap)
{
    const peer_t *me = NULL;
    int same = 0;
    for (int i = 0; i < r->n; i++)
        if (r->p[i].node == node) me = &r->p[i];
    if (!me) {
        snprintf(out, cap, "!%08lx", (unsigned long)node);
        return;
    }
    for (int i = 0; i < r->n; i++) same += !strcmp(r->p[i].nick, me->nick);
    if (same > 1) snprintf(out, cap, "%s#%04lx", me->nick, (unsigned long)(node & 0xFFFF));
    else snprintf(out, cap, "%s", me->nick);
}
