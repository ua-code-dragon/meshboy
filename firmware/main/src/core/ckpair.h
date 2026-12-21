#ifndef CKPAIR_H
#define CKPAIR_H
/* 100-cell checkers as a paired game: the bridge between checkers.c and gpair.c.
 *
 * Move data:  from u8, to u8, count u8, captured squares (count bytes),
 *             u32 hash of the position after the move
 * State data: packed position (19), quiet, endgame, endgame class, result,
 *             last move from, to (255 = none) */
#include "checkers.h"
#include "gpair.h"

typedef struct {
    ck_game_t g;
    uint8_t my_colour;
    bool started;
    ck_move_t last;   /* last move for the display; n = 0: none */
} ckpair_t;

#define CKPAIR_VERSION 1
void ckpair_rules(gp_rules_t *out, ckpair_t *p); /* fills the function table */
size_t ckpair_encode(const ck_move_t *m, const ck_board_t *after, uint8_t *out, size_t cap);
/* Play our own move: board first, then the radio. */
bool ckpair_play(ckpair_t *p, gpair_t *gp, const ck_move_t *m, uint32_t now);
#endif
