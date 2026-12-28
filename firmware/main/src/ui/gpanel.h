#ifndef GPANEL_H
#define GPANEL_H
/*
 * Side panel of the board games (checkers, dots), right of the board: lines of
 * text from the top, buttons from the bottom, and everything about a game with
 * a friend that is not the game itself.
 */
#include <stdbool.h>
#include <stdint.h>
#include "board.h"
#include "ui/ui.h"

#define GPANEL_X 292
#define GPANEL_Y 35
#define GPANEL_W (LCD_W - GPANEL_X - 2)

/* Header with the LIGHT / DARK button of the board. The panel has it as its
 * first button, so gpanel_event() reports it too. */
void gpanel_header(const char *title);

/* buttons of a paired game; a page numbers its own from GPB_GAME */
enum { GPB_BOARD = 0, GPB_SYNC, GPB_LEAVE, GPB_LEAVE_YES, GPB_LEAVE_NO, GPB_COLOUR0, GPB_COLOUR1, GPB_CANCEL, GPB_AGAIN,
       GPB_CLOSE, GPB_GAME };

void gpanel_begin(void);                                  /* clears the panel */
void gpanel_line(uint16_t c, const char *fmt, ...) __attribute__((format(printf, 2, 3))); /* wrapped */
void gpanel_btn(int id, const char *label, int slot);     /* slot 0 is the lowest */
void gpanel_end(void);                                    /* draws the buttons */
int gpanel_event(const touch_ev_t *ev);                   /* id of a pressed button, or -1 */
const char *gpanel_level(int level);                      /* LEVEL: EASY ... */

/* What the paired panel needs to know about the game */
typedef struct {
    uint8_t game;               /* MBG_*, for PLAY AGAIN */
    const char *colour[2];      /* the buttons for choosing the colour */
    const char *you_play;       /* "You play ..." */
    bool my_turn;               /* the board waits for our move */
    const char *turn;           /* the line for our turn */
    bool board;                 /* there is a position to describe */
    void (*info)(void);         /* the game's own lines: counts, last move */
    void (*result)(void);       /* the result by the rules */
    int extra_id;               /* a button above SYNC while it is our turn, 0 = none */
    const char *extra;
} gpanel_pair_t;
void gpanel_pair(const gpanel_pair_t *p);
void gpanel_reset(void);        /* a page was opened: no question is open */

typedef enum { GPA_NONE = 0, GPA_PANEL, GPA_ALL, GPA_LEFT } gpanel_act_t;
/* Handles a paired button and the button of the header; tells what the page
 * must draw again. */
gpanel_act_t gpanel_pair_touch(int id, uint8_t game);
#endif
