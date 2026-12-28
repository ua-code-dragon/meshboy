#ifndef BRICKS_H
#define BRICKS_H
/*
 * Brick breaker ("Блоки"), one player. The platform sends the ball up, every
 * brick breaks at the first hit, and the stage ends with the last brick. Some
 * bricks drop a bonus to catch: two more balls, or a wide platform for a while.
 * A life is lost with the last ball.
 *
 * Hardware-independent logic only (host unit-tested). One br_step() is one
 * BR_FRAME_MS frame. A stage depends on nothing but the seed and its number,
 * the bonuses too, so the same seed gives two players the same bricks.
 * Coordinates: pixels of the playfield, 0..BR_W-1 and 0..BR_H-1; balls are
 * kept in 1/256 pixel.
 */
#include <stdbool.h>
#include <stdint.h>

#define BR_W 480
#define BR_H 288
#define BR_FRAME_MS 20
#define BR_COLS 12
#define BR_ROWS 8
#define BR_CW 40              /* cell of a brick */
#define BR_CH 16
#define BR_TOP 24             /* free space above the first row */
#define BR_BOTTOM (BR_TOP + BR_ROWS * BR_CH)
#define BR_BALL 8             /* balls are squares for the rules, round on the screen */
#define BR_BALLS 6
#define BR_PAD_Y 268
#define BR_PAD_H 8
#define BR_PAD_W 64
#define BR_PAD_WIDE 104
#define BR_PAD_SPEED 8        /* px per frame with the keys */
#define BR_PAD_DRAG 24        /* px per frame when following a finger */
#define BR_BONUS_W 24
#define BR_BONUS_H 12
#define BR_BONUS_SPEED 2      /* px per frame */
#define BR_BONUSES 4          /* falling at the same time */
#define BR_WIDE_FRAMES 750    /* 15 s */
#define BR_LIVES 3

typedef enum {
    BRS_TITLE = 0,
    BRS_READY,                /* the ball lies on the platform */
    BRS_PLAY,
    BRS_PAUSED,
    BRS_CLEAR,                /* the last brick is broken; the next stage follows */
    BRS_OVER
} br_state_t;

typedef enum { BRB_NONE = 0, BRB_MULTI, BRB_WIDE } br_bonus_t;

/* what happened in the last br_step(), for sound and redraw */
enum {
    BRE_BRICK = 1u << 0,
    BRE_PAD = 1u << 1,        /* a ball came back from the platform */
    BRE_BONUS = 1u << 2,      /* a bonus was caught */
    BRE_LOST = 1u << 3,       /* the last ball fell down */
    BRE_RESET = 1u << 4,      /* a new stage: redraw everything */
    BRE_STATE = 1u << 5,      /* st changed */
    BRE_HUD = 1u << 6,        /* score, stage or lives changed */
};

typedef struct {
    bool on;
    int32_t x, y, vx, vy;     /* top-left corner and speed, 1/256 px */
} br_ball_t;

typedef struct {
    uint8_t type;             /* br_bonus_t; BRB_NONE = free slot */
    int16_t x, y;
} br_fall_t;

typedef struct {
    int8_t dir;               /* keys: -1 left, 1 right */
    int16_t target;           /* finger: x for the middle of the platform, -1 = none */
    bool go;                  /* start, launch, go on: whatever comes next */
    bool pause;               /* only while a ball is moving */
} br_input_t;

typedef struct {
    br_state_t st;
    uint32_t seed;            /* of the game; may be changed before br_new() */
    int stage, lives;
    uint32_t score, hi;
    uint16_t row[BR_ROWS];    /* bit c: the brick in column c is there */
    int left;                 /* bricks */
    int16_t pad_x, pad_w;
    int8_t pad_dir;           /* last movement: the ball starts to that side */
    uint16_t wide;            /* frames left */
    uint16_t timer;           /* CLEAR, OVER: frames */
    uint32_t frame;
    uint32_t events;          /* BRE_* */
    br_ball_t ball[BR_BALLS];
    br_fall_t fall[BR_BONUSES];
} br_t;

void br_init(br_t *g, uint32_t seed); /* -> BRS_TITLE, high score 0 */
void br_new(br_t *g);                 /* stage 1, all lives -> BRS_READY */
void br_pause(br_t *g);               /* from outside, when the page is left */
void br_step(br_t *g, const br_input_t *in);

int br_level(uint32_t seed, int stage, uint16_t row[BR_ROWS]); /* number of bricks */
br_bonus_t br_bonus_at(uint32_t seed, int stage, int r, int c);
int br_speed(int stage);              /* of the ball, 1/256 px per frame */
int br_balls(const br_t *g);
#endif
