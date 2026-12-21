#include "worker.h"
#include "hardware/sync.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

static uint32_t s_stack[6 * 1024 / 4];
static void (*volatile s_fn)(void *);
static void *volatile s_arg;

unsigned ck_core(void);
unsigned ck_core(void) { return get_core_num(); }

static void core1(void)
{
    flash_safe_execute_core_init();
    for (;;) {
        while (!s_fn) __wfe();
        __dmb();
        s_fn(s_arg);
        __dmb();
        s_fn = NULL;
    }
}

unsigned worker_stack_free(void)
{
    unsigned n = 0;
    while (n < sizeof(s_stack) / 4 && s_stack[n] == 0xA5A5A5A5u) n++;
    return n * 4;
}

void worker_init(void)
{
    for (unsigned i = 0; i < sizeof(s_stack) / 4; i++) s_stack[i] = 0xA5A5A5A5u;
    multicore_launch_core1_with_stack(core1, s_stack, sizeof(s_stack));
    /* wait until core 1 takes part in the flash lock-out (a few microseconds) */
    for (int i = 0; i < 100 && !multicore_lockout_victim_is_initialized(1); i++) sleep_us(50);
}

bool worker_busy(void)
{
    return s_fn != NULL;
}

bool worker_run(void (*fn)(void *arg), void *arg)
{
    if (s_fn) return false;
    s_arg = arg;
    __dmb();
    s_fn = fn;
    __sev();
    return true;
}
