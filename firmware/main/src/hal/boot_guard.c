#include "boot_guard.h"
#include "hal/boot_trace.h"
#include "hardware/regs/psm.h"
#include "hardware/regs/watchdog.h"
#include "hardware/structs/psm.h"
#include "hardware/structs/watchdog.h"
#include "hardware/irq.h"
#include "hardware/structs/sio.h"
#include "hardware/timer.h"
#include "hardware/watchdog.h"
#include "pico/runtime_init.h"
#include "pico/stdlib.h"

/* scratch[3]: magic, stops in a row, step of the last stop, step now. The other
 * registers: 0..2 sysinfo.c, 4..7 SDK and boot ROM. */
#define REG (watchdog_hw->scratch[3])
#define MAGIC 0xB6u
#define MAGIC_TEST 0xB7u /* low byte: step to hang at */
#define PACK(m, n, stop, now) (((uint32_t)(m) << 24) | ((uint32_t)(n) << 16) | ((uint32_t)(stop) << 8) | (uint32_t)(now))
#define TIMEOUT_MAGIC 0x6ab73121u /* left in scratch[4] by watchdog_enable() */

static uint8_t s_hang = BS_NONE;
static guard_place_t s_place;
static int s_alarm = -1;

/* scratch[5..7] are free unless watchdog_reboot() is given an address, which we
 * never do: pc, lr, and mark | core | kind | exception number */
#define PLACE_MARK 0xFA000000u

static void __attribute__((used, noinline)) __not_in_flash_func(note_place)(const uint32_t *frame, uint32_t kind)
{
    watchdog_hw->scratch[5] = frame[6];
    watchdog_hw->scratch[6] = frame[5];
    watchdog_hw->scratch[7] = PLACE_MARK | (sio_hw->cpuid << 16) | (kind << 12) | (frame[7] & 0x3Fu);
    if (kind == 1) { /* crash: nothing left to wait for */
        hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
        for (;;) tight_loop_contents();
    }
    hw_clear_bits(&timer_hw->inte, 1u << s_alarm); /* once is enough */
    timer_hw->intr = 1u << s_alarm;
}

#define HANDLER(name, kind)                                                                  \
    void __attribute__((naked)) __not_in_flash_func(name)(void)                              \
    {                                                                                        \
        __asm volatile("mov r0, lr\n movs r1, #4\n tst r0, r1\n beq 1f\n mrs r0, psp\n b 2f\n" \
                       "1: mrs r0, msp\n 2: movs r1, #" #kind "\n ldr r2, =note_place\n bx r2\n .ltorg\n"); \
    }
/* Called by the SDK instead of its own panic(), which would stop the device for
 * ever: save the message, then start again. */
void __attribute__((used, noinline, noreturn)) __not_in_flash_func(note_panic)(const char *fmt, uint32_t arg, uint32_t caller)
{
    watchdog_hw->scratch[5] = (uint32_t)fmt;
    watchdog_hw->scratch[6] = caller;
    watchdog_hw->scratch[7] = PLACE_MARK | (sio_hw->cpuid << 16) | (3u << 12) | (arg & 0xFFFu);
    hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
    for (;;) tight_loop_contents();
}
void __attribute__((naked, noreturn)) __not_in_flash_func(guard_panic)(const char *fmt, ...);
void __attribute__((naked, noreturn)) __not_in_flash_func(guard_panic)(const char *fmt, ...)
{
    /* the SDK's wrapper has pushed the caller's return address */
    __asm volatile("ldr r2, [sp]\n ldr r3, =note_panic\n bx r3\n .ltorg\n");
}
void isr_hardfault(void);
HANDLER(isr_hardfault, 1)
static HANDLER(freeze_isr, 2)

void guard_feed(void)
{
    watchdog_hw->load = WATCHDOG_LOAD_BITS; /* 8.3 s once the clocks run */
}

/* First function of the runtime. Clocks are not set up: the watchdog counts the
 * ring oscillator, 1.8 to 12 MHz, nominally 6. */
static void guard_early(void)
{
    uint32_t r = REG;
    uint8_t now = (uint8_t)r, stop = BS_NONE, n = 0;
    watchdog_hw->tick = 12u | WATCHDOG_TICK_ENABLE_BITS;
    hw_clear_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
    hw_set_bits(&psm_hw->wdsel, PSM_WDSEL_BITS & ~(PSM_WDSEL_ROSC_BITS | PSM_WDSEL_XOSC_BITS));
    guard_feed();
    hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
    if ((r >> 24) == MAGIC_TEST) {
        s_hang = now;
    } else if ((r >> 24) == MAGIC && watchdog_hw->reason) {
        bool timeout = now < BS_COUNT || (now == BS_RUNNING && watchdog_hw->scratch[4] == TIMEOUT_MAGIC);
        if (timeout) {
            stop = now;
            n = (uint8_t)(r >> 16);
            if (n < 255) n++;
        }
    }
    uint32_t k = watchdog_hw->scratch[7];
    if ((k & 0xFF000000u) == PLACE_MARK && watchdog_hw->reason) {
        unsigned kind = (k >> 12) & 15u;
        uint32_t a = watchdog_hw->scratch[5];
        s_place.kind = kind == 1 ? 'C' : kind == 3 ? 'P' : 'F';
        s_place.core = (k >> 16) & 1u;
        s_place.pc = a;
        s_place.lr = watchdog_hw->scratch[6];
        s_place.psr = k & (kind == 3 ? 0xFFFu : 0x3Fu);
        if (kind == 3 && a >= 0x10000100u && a < 0x10200000u) s_place.text = (const char *)a;
        if (stop == BS_NONE && now == BS_RUNNING) { /* crashed while running: not a timeout */
            stop = now;
            n = 1;
        }
    }
    watchdog_hw->scratch[7] = 0;
    REG = PACK(MAGIC, n, stop, BS_EARLY);
    if (s_hang == BS_EARLY)
        for (;;) tight_loop_contents();
}
PICO_RUNTIME_INIT_FUNC_HW(guard_early, "00002");

static void set_now(uint8_t s)
{
    REG = (REG & 0xFFFFFF00u) | s;
}

guard_place_t guard_place(void)
{
    return s_place;
}

static void arm_freeze(void)
{
    s_alarm = hardware_alarm_claim_unused(false);
    if (s_alarm < 0) return;
    unsigned irq = hardware_alarm_get_irq_num((unsigned)s_alarm);
    irq_set_exclusive_handler(irq, freeze_isr);
    irq_set_priority(irq, 0);
    hw_set_bits(&timer_hw->inte, 1u << s_alarm);
    irq_set_enabled(irq, true);
    timer_hw->alarm[s_alarm] = timer_hw->timerawl + 6000000u;
}

void guard_step(boot_step_t s)
{
    if (s == BS_MAIN) arm_freeze();
    if (s > BS_MAIN) boot_trace(guard_step_name((boot_step_t)(s - 1)));
    set_now((uint8_t)s);
    guard_feed();
    while (s_hang == s) tight_loop_contents();
}

void guard_running(void)
{
    if (s_alarm >= 0) {
        hw_clear_bits(&timer_hw->inte, 1u << s_alarm);
        irq_set_enabled(hardware_alarm_get_irq_num((unsigned)s_alarm), false);
    }
    set_now(BS_RUNNING);
}

void guard_planned(void)
{
    set_now(BS_PLANNED);
}

boot_step_t guard_last_stop(unsigned *times)
{
    if (times) *times = (REG >> 16) & 0xFFu;
    return (boot_step_t)((REG >> 8) & 0xFFu);
}

const char *guard_step_name(boot_step_t s)
{
    static const char *const k[BS_COUNT] = {"clocks", "main", "sysinfo", "bus", "sd_park", "stdio", "lcd", "lcd_fill", "light",
                                            "core1", "flash_id", "touch+adkey", "settings+link", "splash"};
    if ((unsigned)s < BS_COUNT) return k[s];
    return s == BS_RUNNING ? "main loop" : "none";
}

void guard_test(boot_step_t s)
{
    REG = PACK(MAGIC_TEST, 0, 0, s);
    watchdog_reboot(0, 0, 10);
    for (;;) tight_loop_contents();
}
