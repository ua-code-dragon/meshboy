#ifndef DEBOUNCE_H
#define DEBOUNCE_H
/* Integrating time debouncer for optional digital buttons with press/release
 * counting, hold duration and a separate repeat layer. */
#include <stdbool.h>
#include <stdint.h>

#define DBTN_EV_PRESS   0x01
#define DBTN_EV_RELEASE 0x02
#define DBTN_EV_REPEAT  0x04

typedef struct {
    uint32_t debounce_us, repeat_delay_us, repeat_us;
    bool raw, stable, initialized;
    uint64_t raw_since_us;
    uint64_t press_start_us, next_repeat_us;
    uint32_t presses, releases, repeats, raw_edges;
    uint32_t last_hold_ms, max_hold_ms;
} dbtn_t;

void dbtn_init(dbtn_t *b, uint32_t debounce_ms, uint32_t repeat_delay_ms, uint32_t repeat_ms);
/* raw_pressed: true when the (active-low) input reads pressed. Returns event bits. */
int dbtn_update(dbtn_t *b, bool raw_pressed, uint64_t now_us);
uint32_t dbtn_hold_ms(const dbtn_t *b, uint64_t now_us);
#endif
