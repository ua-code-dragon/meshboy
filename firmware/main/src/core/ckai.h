#ifndef CKAI_H
#define CKAI_H
/*
 * Checkers program: iterative-deepening alpha-beta with a capture extension.
 * Runs to completion in one call, so on the board it runs on core 1 while
 * core 0 keeps the screen, the radio link and the buttons alive.
 */
#include "checkers.h"

typedef struct {
    ck_board_t board;
    uint8_t max_depth;         /* half-moves */
    uint32_t time_ms;          /* stop searching after this time */
    uint32_t (*now_ms)(void);
    uint32_t seed;             /* varies equally good moves */
    volatile bool stop;        /* set from outside to abandon the search */
    /* result */
    ck_move_t best;
    bool found;
    int score, depth;
    uint32_t nodes, took_ms;
} ckai_job_t;

enum { CKAI_EASY = 0, CKAI_MEDIUM, CKAI_HARD, CKAI_LEVELS };
void ckai_level(ckai_job_t *j, int level); /* sets max_depth and time_ms */
const char *ckai_level_name(int level);
void ckai_search(ckai_job_t *j);
#endif
