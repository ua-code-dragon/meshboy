#ifndef GAME_H
#define GAME_H
/*
 * SIGNAL RUN: an original side-scrolling cave flyer (in the style of early
 * 1980s cave shooters). Fly a courier drone through procedurally generated
 * caverns to the relay mast at the end of each stage; shoot drones, bomb
 * jammer towers, dodge ground rockets.
 *
 * Hardware-independent logic only (host unit-tested): terrain generator,
 * ship, objects, collisions, scoring and game states. One game_step() is one
 * GM_FRAME_MS frame; the terrain scrolls one GM_CW-pixel column per frame.
 * Coordinates: x = screen pixels 0..GM_W-1, y = playfield pixels 0..GM_H-1.
 */
#include <stdbool.h>
#include <stdint.h>

#define GM_W 480
#define GM_H 288
#define GM_CW 4                    /* terrain column width, px (= scroll step) */
#define GM_COLS (GM_W / GM_CW)     /* visible columns */
#define GM_RING 256                /* terrain ring buffer, power of two > GM_COLS */
#define GM_FRAME_MS 40
#define GM_SHIP_X 40
#define GM_SHIP_W 24
#define GM_SHIP_H 12
#define GM_SHIP_SPEED 5            /* px per frame; > terrain slope, so always followable */
#define GM_MAX_OBJ 32
#define GM_LIVES 3
#define GM_START_FLOOR 236

typedef enum {
    GO_NONE = 0,
    GO_SHOT,    /* forward laser */
    GO_BOMB,
    GO_JAMMER,  /* ground tower, static */
    GO_ROCKET,  /* ground rocket, launches when the ship approaches */
    GO_DRONE,   /* floats up and down inside the cave */
    GO_RELAY,   /* end-of-stage mast: fly past it to clear the stage */
    GO_BOOM,    /* explosion animation */
    GO_NTYPES
} gm_type_t;

typedef enum { GS_TITLE = 0, GS_PLAY, GS_PAUSED, GS_DYING, GS_CLEAR, GS_OVER } gm_state_t;

/* events raised by the last game_step() (for sound and redraw) */
enum {
    GE_SHOT = 1u << 0,
    GE_BOMB = 1u << 1,
    GE_BOOM = 1u << 2,
    GE_CRASH = 1u << 3,
    GE_CLEAR = 1u << 4,
    GE_RESET = 1u << 5, /* terrain/objects restarted: redraw everything */
    GE_STATE = 1u << 6, /* st changed */
    GE_HUD = 1u << 7,   /* score/lives/stage changed */
};

typedef struct {
    uint8_t type;  /* gm_type_t, GO_NONE = free slot */
    uint8_t state; /* rocket: 0 idle, 1 flying */
    int16_t x, y;  /* top-left */
    int8_t w, h;
    int8_t vx, vy;
    int16_t aux;   /* rocket: trigger distance; boom: age in frames */
} gm_obj_t;

typedef struct {
    bool up, down, fire, bomb;   /* held this frame */
    bool start, pause, bomb_press; /* press edges this frame */
} gm_input_t;

typedef struct {
    uint32_t rng;
    int16_t c, f;      /* current ceiling / floor height */
    int16_t tc, tf;    /* targets */
    int16_t sec_left, wiggle, flat_left, spawn_in;
    uint8_t sec;
    bool relay_done;
} gm_gen_t;

typedef struct {
    gm_state_t st;
    uint32_t seed;
    int stage, lives;
    uint32_t score, hi, kills;
    int32_t scroll;      /* world column shown at screen column 0 */
    int32_t stage_len;   /* world columns in this stage */
    uint16_t ceil[GM_RING], floor[GM_RING]; /* rock above ceil, rock from floor down */
    gm_gen_t gen;
    int16_t ship_y;
    uint8_t fire_cd, bomb_cd;
    uint16_t timer;      /* DYING / CLEAR / OVER countdown, frames */
    uint32_t frame;
    uint32_t events;     /* GE_* from the last step */
    gm_obj_t obj[GM_MAX_OBJ];
    bool autofire;       /* laser fires by itself (one-key-at-a-time AD keypads) */
    bool invulnerable;   /* test aid: crashes are ignored */
    bool enemies;        /* test aid: false = terrain only */
} game_t;

void game_init(game_t *g, uint32_t seed);    /* -> GS_TITLE, keeps nothing */
void game_new(game_t *g);                    /* stage 1, GM_LIVES, score 0 -> GS_PLAY */
void game_restart_stage(game_t *g);          /* regenerate the current stage */
void game_step(game_t *g, const gm_input_t *in);

int game_ceil(const game_t *g, int col);     /* screen column 0..GM_COLS-1 */
int game_floor(const game_t *g, int col);
bool game_rock_at(const game_t *g, int x, int y);
int game_min_gap(int stage);
int game_max_slope(int stage);
int game_points(gm_type_t t, bool flying);
int game_spawn(game_t *g, gm_type_t t, int x, int y); /* slot index or -1 */
int game_count(const game_t *g, gm_type_t t);
#endif
