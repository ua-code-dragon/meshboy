#include "sysinfo.h"
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include "hardware/flash.h"
#include "hardware/structs/vreg_and_chip_reset.h"
#include "hardware/watchdog.h"
#include "pico/flash.h"
#include "pico/unique_id.h"

#define SCRATCH_MAGIC 0x50424447u /* 'PBDG' */
/* scratch[4..7] belong to the SDK/bootrom reboot logic. scratch[0..1] are
 * overwritten by the bootrom only on a reboot-to-BOOTSEL, which merely resets
 * this informational counter. */
#define SCR_MAGIC 0
#define SCR_COUNT 1
#define SCR_SOAK 2

static sysinfo_t s_info;
extern uint32_t __StackOneBottom[], __StackTop[];
extern char __end__[], __HeapLimit[], __data_start__[], __bss_end__[];
#define PAINT 0xA5A5A5A5u

void sysinfo_early(void)
{
    uint32_t cr = vreg_and_chip_reset_hw->chip_reset;
    s_info.por = cr & VREG_AND_CHIP_RESET_CHIP_RESET_HAD_POR_BITS;
    s_info.run_pin = cr & VREG_AND_CHIP_RESET_CHIP_RESET_HAD_RUN_BITS;
    s_info.psm_restart = cr & VREG_AND_CHIP_RESET_CHIP_RESET_HAD_PSM_RESTART_BITS;
    s_info.watchdog = watchdog_caused_reboot();
    s_info.watchdog_timeout = watchdog_enable_caused_reboot();
    if (watchdog_hw->scratch[SCR_MAGIC] == SCRATCH_MAGIC) {
        s_info.boot_count = watchdog_hw->scratch[SCR_COUNT] + 1u;
        s_info.prev_soak_interrupted = watchdog_hw->scratch[SCR_SOAK] == 1u;
    } else {
        s_info.boot_count = 1;
    }
    watchdog_hw->scratch[SCR_MAGIC] = SCRATCH_MAGIC;
    watchdog_hw->scratch[SCR_COUNT] = s_info.boot_count;
    watchdog_hw->scratch[SCR_SOAK] = 0;

    /* paint the unused stack region (core1 stack area + below current SP) */
    uint32_t *p = __StackOneBottom;
    uint32_t sp;
    __asm volatile("mov %0, sp" : "=r"(sp));
    while ((uint32_t)p < sp - 64u) {
        *p++ = PAINT;
    }
    s_info.stack_total = (uint32_t)((uintptr_t)__StackTop - (uintptr_t)__StackOneBottom);
    s_info.heap_total = (uint32_t)((uintptr_t)__HeapLimit - (uintptr_t)__end__);
    pico_get_unique_board_id_string(s_info.board_id, sizeof(s_info.board_id));
}

static void __no_inline_not_in_flash_func(jedec_job)(void *param)
{
    uint8_t tx[4] = {0x9F, 0, 0, 0}, rx[4] = {0};
    flash_do_cmd(tx, rx, 4);
    memcpy(param, rx + 1, 3);
}

void sysinfo_read_flash_id(void)
{
    uint8_t id[3] = {0, 0, 0};
    if (flash_safe_execute(jedec_job, id, 500) == PICO_OK) {
        memcpy(s_info.jedec, id, 3);
        if (id[2] >= 0x10 && id[2] <= 0x1A) {
            s_info.flash_bytes_jedec = 1u << id[2];
        }
    }
}

const sysinfo_t *sysinfo_get(void)
{
    return &s_info;
}

const char *sysinfo_reset_cause(void)
{
    if (s_info.watchdog_timeout) return "WATCHDOG TIMEOUT (lockup)";
    if (s_info.watchdog) return "soft reboot (watchdog_reboot)";
    if (s_info.run_pin) return "RUN pin (RESET button)";
    if (s_info.psm_restart) return "debugger (PSM restart)";
    if (s_info.por) return "power-on/brown-out";
    return "unknown";
}

uint32_t sysinfo_stack_used(void)
{
    const uint32_t *p = __StackOneBottom;
    const uint32_t *top = __StackTop;
    while (p < top && *p == PAINT) {
        p++;
    }
    return (uint32_t)((const char *)top - (const char *)p);
}

uint32_t sysinfo_heap_used(void)
{
    struct mallinfo mi = mallinfo();
    return (uint32_t)mi.uordblks;
}

uint32_t sysinfo_static_ram(void)
{
    return (uint32_t)((uintptr_t)__bss_end__ - (uintptr_t)__data_start__);
}

void sysinfo_set_soak_flag(bool running)
{
    watchdog_hw->scratch[SCR_SOAK] = running ? 1u : 0u;
}

const char *sysinfo_flash_vendor(void)
{
    switch (s_info.jedec[0]) {
    case 0xEF: return "Winbond";
    case 0xC8: return "GigaDevice";
    case 0xC2: return "Macronix";
    case 0x68: return "Boya";
    case 0x5E: return "Zbit";
    case 0x85: return "Puya";
    case 0x20: return "XMC/Micron";
    case 0x0B: return "XTX";
    case 0x00:
    case 0xFF: return "not read";
    default: return "other";
    }
}
