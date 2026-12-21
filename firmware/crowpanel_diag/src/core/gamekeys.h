#ifndef GAMEKEYS_H
#define GAMEKEYS_H
/*
 * Game function -> AD KEY assignment for SIGNAL RUN.
 * AD KEY keys are calibration states 1..5. A valid map is a one-to-one
 * assignment: every function has a different key and every key is used.
 * Editing keeps that invariant: assigning a key that another function holds
 * swaps the two. The guided sequence asks for each function in turn and
 * rejects a key already taken in the same round.
 * Hardware-independent (host unit-tested).
 */
#include <stdbool.h>
#include <stdint.h>

typedef enum { GF_UP = 0, GF_DOWN, GF_FIRE, GF_BOMB, GF_PAUSE, GF_COUNT } gk_func_t;

#define GK_KEYS 5        /* AD KEY states 1..GK_KEYS */
#define GK_MAGIC 0x474B4D31u /* 'GKM1' */
#define GK_VERSION 1

typedef struct {
    uint8_t key[GF_COUNT]; /* AD KEY state (1..5) for each function */
    uint8_t pad[3];
} gk_map_t;

const char *gk_func_name(gk_func_t f);
void gk_default(gk_map_t *m);              /* UP=2 DOWN=3 FIRE=4 BOMB=1 PAUSE=5 */
bool gk_valid(const gk_map_t *m);
bool gk_is_default(const gk_map_t *m);
int gk_func_of(const gk_map_t *m, uint8_t key); /* function holding key, -1 if none */
/* Give key to function f; the function that held it gets f's old key. */
bool gk_assign(gk_map_t *m, gk_func_t f, uint8_t key);

typedef enum { GKS_NEXT = 0, GKS_DONE, GKS_TAKEN, GKS_BAD_KEY, GKS_IDLE } gk_seq_result_t;

typedef struct {
    gk_map_t map;    /* result so far (functions not reached keep old keys) */
    uint8_t step;    /* function being asked for */
    uint8_t used;    /* bit k set: key k taken in this round */
    bool active;
} gk_seq_t;

void gk_seq_start(gk_seq_t *s, const gk_map_t *start);
gk_seq_result_t gk_seq_key(gk_seq_t *s, uint8_t key);
#endif
