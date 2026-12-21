#ifndef TOUCH_INPUT_H
#define TOUCH_INPUT_H
/* Touch polling, press/release debounce, calibration application and
 * calibration persistence state. */
#include <stdbool.h>
#include <stdint.h>
#include "core/touchcal.h"
#include "hal/touch_xpt2046.h"
#include "ui.h"

typedef enum {
    TIN_CAL_SAVED = 0,         /* user calibration loaded from flash */
    TIN_CAL_FALLBACK_MISSING,  /* no record: vendor default in use */
    TIN_CAL_FALLBACK_CORRUPT,  /* record failed CRC/version/plausibility */
    TIN_CAL_UNSAVED,           /* new user calibration, not yet saved */
} tin_cal_state_t;

#define TOUCH_CAL_MAGIC 0x54434C31u /* 'TCL1' */

void tin_init(void);
bool tin_poll(uint64_t now_us, touch_ev_t *ev); /* true when an event is produced */
const touch_raw_t *tin_raw(void);
bool tin_pressed(void);
const touch_cal_t *tin_cal(void);
tin_cal_state_t tin_cal_state(void);
const char *tin_cal_state_name(void); /* English: USB console and reports */
const char *tin_cal_state_text(void); /* the same in the language of the screen */
void tin_set_cal(const touch_cal_t *c, tin_cal_state_t st);
int tin_save_cal(void);           /* explicit operator action */
int tin_erase_cal(void);
void tin_apply(uint16_t rx, uint16_t ry, int16_t *x, int16_t *y);
uint32_t tin_downs(void);
uint32_t tin_ups(void);
uint32_t tin_polls(void);
#endif
