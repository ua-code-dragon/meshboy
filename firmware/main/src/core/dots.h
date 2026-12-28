#ifndef DOTS_H
#define DOTS_H
/*
 * Dots ("Точки"): red and blue put dots on the points of a 12 x 12 grid in
 * turn. Simplified rules:
 *  - The game starts from a cross in the centre: two red and two blue dots.
 *  - A dot that closes a chain of its colour (neighbours in all 8 directions)
 *    around at least one live dot of the other colour captures the area inside:
 *    each live dot of the other colour there scores one point, and no point
 *    inside can be played, used in a chain or scored again. The smallest area
 *    counts. The edge of the board is not a wall.
 *  - An area closed with no dot of the other colour inside is not captured. A
 *    dot put into it is captured at once, unless that dot captures something.
 *  - A player may pass. The game ends after two passes in a row or when no
 *    free point is left. More captured dots wins; the same number is a draw.
 * Hardware-independent, no allocation. Not reentrant: one scratch area.
 */
#include <stdbool.h>
#include <stdint.h>

#define DT_N 12
#define DT_PTS (DT_N * DT_N)
#define DT_PASS 255        /* a move */
#define DT_NONE 254        /* no last move */

/* point states; a live dot is DT_RED + colour */
enum { DT_EMPTY = 0, DT_RED, DT_BLUE,
       DT_AREA_RED, DT_AREA_BLUE,    /* empty point in a captured area */
       DT_RED_TAKEN, DT_BLUE_TAKEN }; /* captured dot (the area is the other colour's) */
enum { DT_SIDE_RED = 0, DT_SIDE_BLUE = 1 };

typedef enum { DT_ONGOING = 0, DT_RED_WINS, DT_BLUE_WINS, DT_DRAW } dt_result_t;

typedef struct {
    uint8_t p[DT_PTS];
    uint8_t side;      /* to move */
    uint8_t passes;    /* passes in a row */
    uint8_t last;      /* last move: point, DT_PASS or DT_NONE */
    uint8_t score[2];  /* dots captured by red, by blue */
    uint8_t free;      /* empty points */
    uint16_t ply;      /* moves made, passes included */
    dt_result_t result;
} dt_game_t;

void dt_init(dt_game_t *g, int first_side);
bool dt_legal(const dt_game_t *g, int move);  /* point or DT_PASS */
void dt_play(dt_game_t *g, int move);         /* a legal move; passes the turn */
int dt_owner(uint8_t state);                  /* colour of the area a point is in, -1 none */
uint32_t dt_hash(const dt_game_t *g);
const char *dt_result_name(dt_result_t r);

/* A move for the side to move: 0 easy, 1 medium, 2 hard. A few milliseconds. */
#define DT_LEVELS 3
int dt_ai(const dt_game_t *g, int level, uint32_t seed);

/* Position for the radio: 144 points x 3 bits, side and passes, last move */
#define DT_PACK 56
void dt_pack(const dt_game_t *g, uint8_t out[DT_PACK]);
bool dt_unpack(const uint8_t in[DT_PACK], dt_game_t *g);
#endif
