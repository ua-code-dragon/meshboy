#ifndef MB_H
#define MB_H
/*
 * What the pages of the main firmware share: the running services, the three
 * modes, the header with tabs and radio status, short notices.
 */
#include <stdbool.h>
#include <stdint.h>
#include "core/bricks.h"
#include "core/ckpair.h"
#include "core/comm.h"
#include "core/dtpair.h"
#include "core/gpair.h"
#include "core/settings.h"
#include "hal/persist.h"
#include "ui/ui.h"

#define PERSIST_SLOT_MESHBOY ((persist_slot_t)4) /* flash 0x1FB000, next to the diag records */
#define PERSIST_SLOT_KEYS ((persist_slot_t)5)    /* flash 0x1FA000: keys of the games */

extern comm_t g_comm;
extern gpair_t g_pair;
extern ckpair_t g_ck;          /* board of a paired game of checkers */
extern dtpair_t g_dt;          /* board of a paired game of dots */
extern mb_settings_t g_set;

uint32_t mb_ms(void);
void mb_init(void);            /* settings, link, services; before the first page */
void mb_service(uint64_t now); /* every main loop, whatever is on the screen */
persist_status_t mb_save_settings(void);
persist_status_t mb_save_board(void);    /* only g_set.board_dark; the other settings wait for SAVE */
bool mb_settings_saved(void);  /* a valid record exists in flash */

/* --------------------------------------------------------------- modes */
typedef enum { MODE_CONFIG = 0, MODE_CHAT, MODE_GAMES, MODE_COUNT } mb_mode_t;
mb_mode_t mode_current(void);
void mode_open(mb_mode_t m);
void mode_next(void);
void mode_keep(void);            /* the next text-entry or people page belongs to this mode */

/* -------------------------------------------------------------- header */
void mb_tabs(void);                        /* header of the first page of a mode */
int mb_tabs_touch(const touch_ev_t *ev);   /* mode to open, or -1 */
void mb_header(const char *title);         /* header with BACK */
void mb_status_tick(void);                 /* radio, new messages, clock at the right */
void mb_time_text(uint32_t unix_s, char out[6]); /* local HH:MM or --:-- */

/* A notice over the header for a few seconds. On test pages only a beep. */
void toast(uint16_t color, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
bool toast_active(void);
void beep(uint32_t hz, uint32_t ms);       /* silent when sound is off */
int mb_cell_w(uint32_t cp);                /* width of a character in 8-pixel columns */
/* Why a game ended, in the language of the screen (gpanel.c). The USB
 * console keeps mbp_reason_name(). */
const char *mb_reason_text(uint8_t reason);

/* Keys for a page: true once per press. keys_pressed() is the key or button
 * that has this function in the games (core/keymap.h), keys_input() one input,
 * keys_button() a button. keys_sync() in enter() forgets the presses made
 * before. */
#include "core/keymap.h"
#include "hal/buttons.h"
typedef struct { uint32_t n[KI_AD_LAST + 1], b[BTN_COUNT]; } keywatch_t;
void keys_sync(keywatch_t *k);
bool keys_input(keywatch_t *k, int in);
bool keys_pressed(keywatch_t *k, key_func_t f);
bool keys_button(keywatch_t *k, btn_id_t b);
bool keys_held(key_func_t f);
const keymap_t *keys_map(void);
bool keys_map_saved(void);                 /* the map comes from flash */
persist_status_t keys_map_save(const keymap_t *m); /* also takes effect */
const char *keys_label(int in);            /* "K1", or the label from the calibration; "A" */
const char *keys_func_text(int f);         /* in the language of the screen */
void keys_simulate(int in);                /* one press, for tests over USB */
void keys_open(void);                      /* the key setup; it returns to this page */

/* --------------------------------------------------------------- pages */
extern const page_t page_comm, page_link, page_wiring, page_chat, page_people, page_games,
    page_checkers, page_dots, page_bricks, page_kbd, page_keys;

/* Text entry. done() gets NULL when the user went back. */
typedef struct {
    const char *title, *hint, *ok;
    char initial[MBP_TEXT_MAX + 1];
    uint16_t max_bytes, max_cps;
    bool latin;                       /* start with the Latin layout */
    void (*done)(const char *text);   /* must open the next page */
} kbd_req_t;
void kbd_open(const kbd_req_t *r);
const char *kbd_text(void);        /* what has been typed, also after leaving */

/* Choose a person. done(): node number, MTC_BROADCAST, or 0 when cancelled. */
void people_open(const char *title, const char *all_label, void (*done)(uint32_t node));

void chat_set_recipient(uint32_t node);
void link_test_internal(void);
void link_test_print(void);
void checkers_open_solo(void);
void checkers_open_pair(void);
bool checkers_solo_running(void);
void checkers_solo_service(void);
void checkers_solo_info(void);     /* prints state and search figures */
void dots_open_solo(void);
void dots_open_pair(void);
bool dots_solo_running(void);
void dots_solo_service(void);      /* the program moves on core 0 */
void dots_info(void);
br_t *bricks_state(void);
bool bricks_running(void);         /* a game was left with MODE and waits */
void bricks_info(void);
void games_open_pair(void);        /* the page of the paired game */
void games_resume(void);           /* GAMES mode: the game that is going on, or the list */

/* Header of each page, redrawn when a notice ends */
void page_menu_header(void);
void page_comm_header(void);
void page_chat_header(void);
void page_people_header(void);
void page_games_header(void);
void page_checkers_header(void);
void page_dots_header(void);
void page_bricks_header(void);
void page_game_header(void);
void page_kbd_header(void);
void page_keys_header(void);

/* Bench test over USB: both devices play random legal moves */
extern bool g_autoplay;
#endif
