#ifndef SCREENSAVER_H
#define SCREENSAVER_H
/*
 * Idle screensaver. Starts only when ALL of these hold:
 *   - CFG_SAVER_IDLE_S > 0 and that long without user activity,
 *   - the main menu is the current page (never inside a test page),
 *   - no test is RUNNING, no finger on the panel, buzzer silent.
 * While active the mascot drifts over a black screen, the bottom line shows
 * uptime and the PASS/FAIL tally, and the backlight is dimmed to
 * CFG_SAVER_BL_PCT. Activity = any touch event, any AD KEY event, any
 * serial command, any page change. Waking restores the backlight and redraws
 * the menu; the waking touch (DOWN..UP) is swallowed so it cannot press a
 * menu tile.
 */
#include <stdbool.h>
#include <stdint.h>
#include "ui.h"

void saver_init(uint64_t now_us);
void saver_activity(uint64_t now_us);
/* Call for every touch event before the page sees it. True = consumed. */
bool saver_filter_touch(const touch_ev_t *ev, uint64_t now_us);
/* Call every loop. True while the saver owns the screen (skip ui_tick). */
bool saver_service(uint64_t now_us);
bool saver_active(void);
uint32_t saver_activations(void);
#endif
