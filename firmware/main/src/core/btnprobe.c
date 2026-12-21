#include "btnprobe.h"
#include <string.h>
#include "lang/mb_lang.h"

void bp_init(bprobe_t *b, const uint8_t *gpios, int n)
{
    memset(b, 0, sizeof(*b));
    b->n = n > BP_MAX ? BP_MAX : n;
    for (int i = 0; i < b->n; i++) b->p[i].gpio = gpios[i];
}

const char *bp_class_name(bp_class_t c)
{
    static const char *const k[] = {"?", "open", "GND", "3V3"};
    return (unsigned)c < 4 ? k[c] : "?";
}

const char *bp_class_text(bp_class_t c)
{
    static const char *const k[] = {"?", TXT_MBTN_CLS_OPEN, "GND", "3V3"};
    return (unsigned)c < 4 ? k[c] : "?";
}

bool bp_feed(bprobe_t *b, int i, bool pu, bool pd, uint32_t now)
{
    bp_pin_t *p = &b->p[i];
    bp_class_t c = pu && !pd ? BPC_OPEN : !pu && !pd ? BPC_LOW : pu && pd ? BPC_HIGH : BPC_UNKNOWN;
    if (c == BPC_UNKNOWN) return false; /* changed between the two readings */
    if (c != p->cand) {
        p->cand = c;
        p->t_cand = now;
        return false;
    }
    if (now - p->t_cand < BP_DEBOUNCE_MS) return false;
    if (!p->settled) { /* first stable class = resting state */
        p->settled = true;
        p->idle = p->cls = c;
        return false;
    }
    if (c != p->cls) {
        p->cls = c;
        bool down = c != p->idle;
        bool edge = down && !p->down;
        p->down = down;
        if (edge) {
            p->t_down = now;
            p->presses++;
            return true;
        }
    } else if (p->down && now - p->t_down > BP_RELEARN_MS) {
        p->idle = c; /* held at power-on, or a wire was connected */
        p->down = false;
    }
    return false;
}
