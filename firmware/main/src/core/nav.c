#include "nav.h"
#include <stdlib.h>

/* reading order */
static int cmp(const nav_pt_t *a, const nav_pt_t *b)
{
    return a->y != b->y ? a->y - b->y : a->x - b->x;
}

int nav_move(const nav_pt_t *p, int n, int at, int dx, int dy)
{
    if (n <= 0) return -1;
    int end = 0, next = -1;       /* the first or last place, the next one */
    int dir = at < 0 ? 1 : dx ? dx : dy;
    if (at >= 0 && !dir) return at;
    for (int i = 0; i < n; i++) {
        if (cmp(&p[i], &p[end]) * dir < 0) end = i;
        if (at < 0) continue;
        bool ahead = dx ? cmp(&p[i], &p[at]) * dir > 0 : (p[i].y - p[at].y) * dir > 0;
        if (ahead && (next < 0 || cmp(&p[i], &p[next]) * dir < 0)) next = i;
    }
    if (next < 0) next = end;     /* continue at the other end */
    if (at < 0 || dx) return next;
    int row = p[next].y, best = next;
    for (int i = 0; i < n; i++)
        if (p[i].y == row && abs(p[i].x - p[at].x) < abs(p[best].x - p[at].x)) best = i;
    return best;
}
