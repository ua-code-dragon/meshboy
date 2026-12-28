#ifndef SPLASH_H
#define SPLASH_H
/* Boot splash shown during the 3 s touch-recovery window (no extra boot
 * time): firmware identity and states on the left, mascot on the right. */
#include <stdint.h>

void splash_draw(void);
void splash_countdown(uint32_t left_ms);
void splash_holding(uint32_t held_ms, uint16_t z);
#endif
