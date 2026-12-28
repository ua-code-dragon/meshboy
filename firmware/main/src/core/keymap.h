#ifndef KEYMAP_H
#define KEYMAP_H
/*
 * Which key does what in the games: seven functions on seven inputs, the keys
 * K1..K5 of the AD KEY module and the buttons A and B. A valid map is one to
 * one; editing keeps it so, because an input that another function has is
 * swapped. MODE is not in the map: it always switches the modes.
 *
 * SIGNAL RUN steers up and down only, so there RIGHT also fires, LEFT also
 * drops a bomb and ENTER pauses. In the board games and in the list of games
 * FIRE is the same as ENTER, and BOMB goes back.
 */
#include <stdbool.h>
#include <stdint.h>

typedef enum { KF_LEFT = 0, KF_UP, KF_DOWN, KF_RIGHT, KF_ENTER, KF_FIRE, KF_BOMB, KF_COUNT } key_func_t;

/* inputs: 1..5 are the AD KEY calibration states K1..K5 */
enum { KI_AD_LAST = 5, KI_A = 6, KI_B = 7, KI_LAST = KI_B };
_Static_assert((int)KI_LAST == (int)KF_COUNT, "one input for every function");

#define KEYMAP_MAGIC 0x4D424B31u /* 'MBK1' */
#define KEYMAP_VERSION 1

typedef struct {
    uint8_t in[KF_COUNT]; /* input of each function */
    uint8_t pad;
} keymap_t;

const char *key_func_name(int f);              /* English, for the USB console */
void keymap_default(keymap_t *m);              /* LEFT K1, UP K2, DOWN K3, RIGHT K4, ENTER K5, FIRE A, BOMB B */
bool keymap_valid(const keymap_t *m);
bool keymap_is_default(const keymap_t *m);
int keymap_func_of(const keymap_t *m, int in); /* -1 if none */
bool keymap_assign(keymap_t *m, int f, int in); /* the function that had the input gets the old one of f */

/* Asks for one function after another. The map stays valid at every step, so
 * it may be stopped and saved at any time, for example without the buttons.
 * The last function gets the input that is left. */
typedef enum { KMS_NEXT = 0, KMS_DONE, KMS_TAKEN, KMS_BAD } keymap_step_t;
typedef struct {
    keymap_t map;
    uint8_t step; /* function being asked for */
    uint8_t used; /* bit n: input n was given in this round */
    bool active;
} keymap_seq_t;
void keymap_seq_start(keymap_seq_t *s, const keymap_t *from);
keymap_step_t keymap_seq_key(keymap_seq_t *s, int in);
#endif
