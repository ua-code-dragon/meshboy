#ifndef OUTPUTS_H
#define OUTPUTS_H
/* Backlight (GP18 -> Q1 low-side switch) and passive buzzer (GP14 -> Q2).
 * Both pins are forced LOW at the very beginning of main() for safety: a
 * magnetic buzzer must never see a DC level for long. */
#include <stdbool.h>
#include <stdint.h>
void outputs_early_safe(void);
void backlight_init(void);
void backlight_set_pct(uint8_t pct);
uint8_t backlight_get_pct(void);
void buzzer_init(void);
void buzzer_beep(uint32_t freq_hz, uint32_t ms);
void buzzer_service(void); /* call from the main loop: stops the tone */
bool buzzer_active(void);
#endif
