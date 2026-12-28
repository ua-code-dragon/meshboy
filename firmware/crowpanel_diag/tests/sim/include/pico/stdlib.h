/* Host simulation shim for the Pico SDK (only what the UI layer uses). */
#ifndef SIM_PICO_STDLIB_H
#define SIM_PICO_STDLIB_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
extern uint64_t g_sim_time_us;
static inline uint64_t time_us_64(void) { return g_sim_time_us; }
typedef uint64_t absolute_time_t;
static inline absolute_time_t get_absolute_time(void) { return g_sim_time_us; }
static inline uint32_t to_ms_since_boot(absolute_time_t t) { return (uint32_t)(t / 1000u); }
static inline void sleep_ms(uint32_t ms) { g_sim_time_us += (uint64_t)ms * 1000u; }
static inline void tight_loop_contents(void) {}
#define PICO_ERROR_TIMEOUT (-1)
static inline int getchar_timeout_us(uint32_t t) { (void)t; return PICO_ERROR_TIMEOUT; }
#endif
