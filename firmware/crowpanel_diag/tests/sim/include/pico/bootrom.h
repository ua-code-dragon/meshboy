#ifndef SIM_BOOTROM_H
#define SIM_BOOTROM_H
#include <stdint.h>
#include <stdlib.h>
static inline void reset_usb_boot(uint32_t a, uint32_t b) { (void)a; (void)b; abort(); }
#endif
