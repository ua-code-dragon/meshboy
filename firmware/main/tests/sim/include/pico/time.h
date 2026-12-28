#ifndef SIM_PICO_TIME_H
#define SIM_PICO_TIME_H
/* SIMULATED repeating timer: one, called by sim_timer() */
#include <stdbool.h>
#include <stdint.h>
typedef struct repeating_timer repeating_timer_t;
typedef bool (*repeating_timer_callback_t)(repeating_timer_t *t);
struct repeating_timer { repeating_timer_callback_t callback; };
extern repeating_timer_t *g_timer;
static inline bool add_repeating_timer_ms(int32_t ms, repeating_timer_callback_t cb, void *u, repeating_timer_t *out)
{
    (void)ms; (void)u;
    out->callback = cb;
    g_timer = out;
    return true;
}
static inline void busy_wait_us(uint64_t us) { (void)us; }
#endif
