#ifndef SIM_WATCHDOG_H
#define SIM_WATCHDOG_H
#include <stdint.h>
#include <stdlib.h>
static inline void watchdog_update(void) {}
static inline void watchdog_reboot(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; abort(); }
#endif
