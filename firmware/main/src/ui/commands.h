#ifndef COMMANDS_H
#define COMMANDS_H
/* USB commands of the main firmware, for setting up and bench tests. */
#include <stdbool.h>
#include "ui/ui.h"
void commands_help(void);
bool commands_exec(const char *c);                /* false = not one of ours */
bool commands_touch(uint64_t now, touch_ev_t *ev); /* touch made by "tap x y" */
#endif
