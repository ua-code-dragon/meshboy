#ifndef TOUCH_XPT2046_H
#define TOUCH_XPT2046_H
/*
 * XPT2046 raw access. Conversion commands are identical to the vendor
 * TFT_eSPI 2.5.43 Extensions/Touch.cpp: 0xD0 -> raw "x", 0x90 -> raw "y",
 * pressure z = 4095 + Z1(0xB0) - Z2(0xC0). The driver supplies raw x/y,
 * pressure z and the PENIRQ line level; there is no multitouch.
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t x, y, z;     /* raw 12-bit position (median of 3) and pressure */
    uint16_t spread;      /* max-min of the position samples (raw counts) */
    bool pressed;         /* z above threshold and samples consistent */
    bool penirq_low;      /* PENIRQ level sampled before the conversion */
} touch_raw_t;

void touch_init(void);
uint16_t touch_read_z(void);
/* Full read: pressure, then 3 position samples + median. */
void touch_read(touch_raw_t *out, uint16_t z_threshold, uint16_t spread_max);
bool touch_penirq_low(void);
#endif
