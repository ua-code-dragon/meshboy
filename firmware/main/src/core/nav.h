#ifndef NAV_H
#define NAV_H
/*
 * Moving a cursor with LEFT, UP, DOWN, RIGHT between places on the screen:
 * pieces, target squares, buttons. LEFT and RIGHT go through all of them in
 * reading order, so every place can be reached; UP and DOWN go to the nearest
 * place of the next row that has one. Both continue at the other end.
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct { int16_t x, y; } nav_pt_t;

/* Index of the new place; the first one if at < 0; -1 if there is none. */
int nav_move(const nav_pt_t *p, int n, int at, int dx, int dy);
#endif
