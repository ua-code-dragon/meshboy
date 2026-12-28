#ifndef SIM_GPIO_H
#define SIM_GPIO_H
#include <stdbool.h>
static inline void gpio_init(unsigned p) { (void)p; }
static inline void gpio_set_dir(unsigned p, bool o) { (void)p; (void)o; }
static inline void gpio_pull_up(unsigned p) { (void)p; }
static inline bool gpio_get(unsigned p) { (void)p; return true; }
#define GPIO_IN 0
#endif
