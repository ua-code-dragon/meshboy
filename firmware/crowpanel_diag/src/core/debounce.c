#include "debounce.h"
#include <string.h>

void dbtn_init(dbtn_t *b, uint32_t debounce_ms, uint32_t repeat_delay_ms, uint32_t repeat_ms)
{
    memset(b, 0, sizeof(*b));
    b->debounce_us = debounce_ms * 1000u;
    b->repeat_delay_us = repeat_delay_ms * 1000u;
    b->repeat_us = repeat_ms * 1000u;
}

int dbtn_update(dbtn_t *b, bool raw_pressed, uint64_t now_us)
{
    int ev = 0;
    if (!b->initialized) {
        b->initialized = true;
        b->raw = raw_pressed;
        b->stable = raw_pressed;
        b->raw_since_us = now_us;
        if (raw_pressed) {
            b->press_start_us = now_us;
            b->next_repeat_us = now_us + b->repeat_delay_us;
        }
        return 0;
    }
    if (raw_pressed != b->raw) {
        b->raw = raw_pressed;
        b->raw_since_us = now_us;
        b->raw_edges++;
    }
    if (b->raw != b->stable && now_us - b->raw_since_us >= b->debounce_us) {
        b->stable = b->raw;
        if (b->stable) {
            b->presses++;
            b->press_start_us = now_us;
            b->next_repeat_us = now_us + b->repeat_delay_us;
            ev |= DBTN_EV_PRESS;
        } else {
            b->releases++;
            b->last_hold_ms = (uint32_t)((now_us - b->press_start_us) / 1000u);
            if (b->last_hold_ms > b->max_hold_ms) {
                b->max_hold_ms = b->last_hold_ms;
            }
            ev |= DBTN_EV_RELEASE;
        }
    }
    if (b->stable && b->repeat_us && now_us >= b->next_repeat_us) {
        b->repeats++;
        b->next_repeat_us = now_us + b->repeat_us;
        ev |= DBTN_EV_REPEAT;
    }
    return ev;
}

uint32_t dbtn_hold_ms(const dbtn_t *b, uint64_t now_us)
{
    return b->stable ? (uint32_t)((now_us - b->press_start_us) / 1000u) : 0u;
}
