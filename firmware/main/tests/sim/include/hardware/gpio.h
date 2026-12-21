#ifndef SIM_GPIO_H
#define SIM_GPIO_H
/* SIMULATED pins with pulls and a wire that can be open, at GND or at 3V3 */
#include <stdbool.h>
#define GPIO_IN 0
enum { SW_OPEN = 0, SW_GND, SW_VCC };
extern int g_wire[30], g_pull[30];
static inline void gpio_init(unsigned p) { (void)p; }
static inline void gpio_set_dir(unsigned p, bool o) { (void)p; (void)o; }
static inline void gpio_pull_up(unsigned p) { g_pull[p] = 1; }
static inline void gpio_pull_down(unsigned p) { g_pull[p] = -1; }
static inline void gpio_disable_pulls(unsigned p) { g_pull[p] = 0; }
static inline bool gpio_get(unsigned p) { return g_wire[p] == SW_OPEN ? g_pull[p] > 0 : g_wire[p] == SW_VCC; }
#endif
