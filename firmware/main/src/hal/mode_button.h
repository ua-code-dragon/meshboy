#ifndef MODE_BUTTON_H
#define MODE_BUTTON_H
/* The button that switches modes. Its GPIO is either saved in the settings or
 * unknown; then every candidate pin is watched (core/btnprobe.h). */
#include <stdbool.h>
#include <stdint.h>
#include "core/btnprobe.h"
void mbtn_init(uint8_t pin);          /* GPIO, or MBS_BTN_AUTO for all candidates */
bool mbtn_service(uint32_t now_ms);   /* true once per press */
int mbtn_last_pin(void);              /* GPIO pressed last, -1 = none yet */
const bprobe_t *mbtn_probe(void);
#endif
