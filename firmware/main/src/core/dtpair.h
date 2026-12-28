#ifndef DTPAIR_H
#define DTPAIR_H
/* Dots as a paired game: the bridge between dots.c and gpair.c.
 *
 * Move data:  point u8 (y * 12 + x, 255 = pass), u32 hash of the position after
 * State data: packed position (DT_PACK = 56 bytes) */
#include "dots.h"
#include "gpair.h"

typedef struct {
    dt_game_t g;
    uint8_t my_colour;
    bool started;
} dtpair_t;

#define DTPAIR_VERSION 1
void dtpair_rules(gp_rules_t *out, dtpair_t *p); /* fills the function table */
/* Play our own move: board first, then the radio. */
bool dtpair_play(dtpair_t *p, gpair_t *gp, int move, uint32_t now);
#endif
