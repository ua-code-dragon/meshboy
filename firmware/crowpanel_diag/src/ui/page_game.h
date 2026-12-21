#ifndef PAGE_GAME_H
#define PAGE_GAME_H
/* Menu item 6: SIGNAL RUN (core/game.c), controlled with the AD KEY module.
 * Default keys: UP K2, DOWN K3, FIRE K4, BOMB K1, PAUSE K5 (K<n> = AD KEY
 * calibration state n); KEY SETUP on the title reassigns them and SAVE
 * stores the map in flash (PERSIST_SLOT_GAME). Needs a valid AD KEY
 * calibration. */
#include <stdbool.h>
#include <stdint.h>
#include "core/game.h"
#include "core/gamekeys.h"

const gk_map_t *page_game_keymap(void);
bool page_game_in_setup(void);

uint32_t page_game_hiscore(void);
game_t *page_game_state(void); /* host simulation / diagnostics */
#endif
