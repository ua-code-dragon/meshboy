#ifndef CHECKERS_H
#define CHECKERS_H
/*
 * 100-cell checkers: international draughts on a 10x10 board.
 *  - 20 men each on the dark squares; squares are numbered 1..50 as in the
 *    official rules (0..49 in the code), square 1 is at the top, Black's side.
 *  - Men move one square forward, capture forward and backward.
 *  - Kings move and capture along the whole diagonal.
 *  - Capturing is compulsory and the longest capture must be taken.
 *  - Captured pieces leave the board after the whole move; no piece may be
 *    jumped twice. A man is crowned only if the move ends on the last row.
 *  - A side that cannot move loses.
 *  - Draw: the same position with the same side to move for the third time;
 *    25 moves by each side with kings only and no capture; one king against
 *    three pieces with a king for 16 moves each, against two or fewer (with a
 *    king) for 5 moves each.
 * Hardware-independent, no allocation.
 */
#include <stdbool.h>
#include <stdint.h>

#define CK_SQ 50
#define CK_MAX_MOVES 128
#define CK_MAX_PATH 21

enum { CK_EMPTY = 0, CK_WM = 1, CK_BM = 2, CK_WK = 3, CK_BK = 4 };
enum { CK_WHITE = 0, CK_BLACK = 1 };
#define CK_IS(p, side) ((p) != CK_EMPTY && ((p) & 1) == ((side) == CK_WHITE))
#define CK_KING(p) ((p) >= CK_WK)

typedef struct {
    uint8_t sq[CK_SQ];
    uint8_t side;      /* to move */
} ck_board_t;

typedef struct {
    uint64_t cap;      /* bit i: the piece on square i is captured */
    uint8_t n;         /* squares in path, including the start */
    uint8_t path[CK_MAX_PATH];
} ck_move_t;

typedef struct {
    ck_move_t m[CK_MAX_MOVES];
    int n;
    bool overflow;
} ck_list_t;

typedef enum {
    CK_ONGOING = 0, CK_WHITE_WINS, CK_BLACK_WINS,
    CK_DRAW_REPEAT, CK_DRAW_25, CK_DRAW_16, CK_DRAW_5, CK_DRAW_AGREED,
} ck_result_t;

typedef struct {
    ck_board_t b;
    uint16_t ply;          /* half-moves made */
    uint8_t quiet;         /* half-moves in a row with a king and no capture */
    uint8_t endgame;       /* half-moves in the current "one king" ending */
    uint8_t endgame_class; /* 0 none, 16 or 5 */
    uint8_t nhist;
    uint32_t hist[51];     /* position hashes since the last man move or capture */
    ck_result_t result;
} ck_game_t;

static inline int ck_row(int s) { return s / 5; }
static inline int ck_col(int s) { return (s % 5) * 2 + ((s / 5) % 2 == 0 ? 1 : 0); }
int ck_square(int row, int col); /* -1 for a light square or outside */
int ck_step(int s, int dir);     /* dir 0 NW, 1 NE, 2 SW, 3 SE; -1 at the edge */

void ck_board_init(ck_board_t *b, int first_side);
void ck_moves(const ck_board_t *b, ck_list_t *l);
void ck_apply(ck_board_t *b, const ck_move_t *m); /* also passes the turn */
uint32_t ck_hash(const ck_board_t *b);
int ck_popcount(uint64_t v);
static inline int ck_end(const ck_move_t *m) { return m->path[m->n - 1]; }
/* Same effect on the board (the route may differ) */
static inline bool ck_same(const ck_move_t *a, const ck_move_t *b)
{
    return a->path[0] == b->path[0] && ck_end(a) == ck_end(b) && a->cap == b->cap;
}

void ck_game_init(ck_game_t *g, int first_side);
/* Plays a move from the legal list and updates the result. */
void ck_game_play(ck_game_t *g, const ck_move_t *m);
static inline bool ck_is_draw(ck_result_t r) { return r >= CK_DRAW_REPEAT; }
const char *ck_result_name(ck_result_t r);

/* Compact position for the radio: 50 squares x 3 bits + side = 19 bytes */
#define CK_PACK 19
void ck_pack(const ck_board_t *b, uint8_t out[CK_PACK]);
bool ck_unpack(const uint8_t in[CK_PACK], ck_board_t *b);
#endif
