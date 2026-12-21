#ifndef BTNPROBE_H
#define BTNPROBE_H
/*
 * Finds and reads a push button whose GPIO and wiring are not known.
 *
 * Each candidate pin is an input, read alternately with the internal pull-up
 * and pull-down. The two readings tell what is connected:
 *   follows the pulls   nothing, or an open button
 *   low both times      connected to GND (or an external pull-down)
 *   high both times     connected to 3V3 (or an external pull-up)
 * Pressing a button of any kind changes this class, so it works for buttons to
 * GND, to 3V3 and for modules with their own resistor. Nothing is ever driven.
 */
#include <stdbool.h>
#include <stdint.h>

#define BP_MAX 9
#define BP_DEBOUNCE_MS 30
#define BP_RELEARN_MS 10000 /* "pressed" this long: it is the resting state */

typedef enum { BPC_UNKNOWN = 0, BPC_OPEN, BPC_LOW, BPC_HIGH } bp_class_t;

typedef struct {
    uint8_t gpio;
    bp_class_t idle, cls, cand;
    uint32_t t_cand, t_down;
    bool down, settled;
    uint32_t presses;
} bp_pin_t;

typedef struct {
    bp_pin_t p[BP_MAX];
    int n;
} bprobe_t;

void bp_init(bprobe_t *b, const uint8_t *gpios, int n);
/* One pair of readings of pin i. Returns true when a press begins. */
bool bp_feed(bprobe_t *b, int i, bool with_pullup, bool with_pulldown, uint32_t now);
const char *bp_class_name(bp_class_t c); /* USB console: ?, open, GND, 3V3 */
const char *bp_class_text(bp_class_t c); /* screen */
#endif
