#ifndef WORKER_H
#define WORKER_H
/* Core 1 as a background worker for long calculations (the checkers program).
 * Must be started before the first flash write: the SDK refuses to write while
 * core 1 is not registered for the flash lock-out. */
#include <stdbool.h>
void worker_init(void);
bool worker_busy(void);
unsigned worker_stack_free(void); /* bytes never used so far */
bool worker_run(void (*fn)(void *arg), void *arg); /* false = busy */
#endif
