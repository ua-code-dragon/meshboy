#ifndef SYSINFO_H
#define SYSINFO_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t jedec[3];         /* manufacturer, memory type, capacity code */
    uint32_t flash_bytes_jedec; /* 1 << capacity code, 0 if unknown */
    char board_id[2 * 8 + 1];
    bool por, run_pin, psm_restart, watchdog, watchdog_timeout;
    uint32_t boot_count;      /* watchdog scratch counter, see README */
    bool prev_soak_interrupted;
    uint32_t stack_total, heap_total;
} sysinfo_t;

void sysinfo_early(void);          /* call first in main(): capture reset cause */
void sysinfo_read_flash_id(void);  /* JEDEC 0x9F via flash_safe_execute */
const sysinfo_t *sysinfo_get(void);
const char *sysinfo_reset_cause(void);
uint32_t sysinfo_stack_used(void); /* high-water mark from stack painting */
uint32_t sysinfo_heap_used(void);
uint32_t sysinfo_static_ram(void);
void sysinfo_set_soak_flag(bool running);
const char *sysinfo_flash_vendor(void);

/* The reset cause and the flash maker as the screen shows them (lang/lang.h).
 * sysinfo_reset_cause() and sysinfo_flash_vendor() stay English: the USB
 * console and the reports print them. Inline, because the host simulations
 * replace sysinfo.c. */
#include <string.h>
#include "lang/lang.h"
static inline const char *sysinfo_reset_cause_text(void)
{
    const sysinfo_t *s = sysinfo_get();
    if (s->watchdog_timeout) return TXT_SYS_RESET_LOCKUP;
    if (s->watchdog) return TXT_SYS_RESET_SOFT;
    if (s->run_pin) return TXT_SYS_RESET_PIN;
    if (s->psm_restart) return TXT_SYS_RESET_DEBUGGER;
    if (s->por) return TXT_SYS_RESET_POWER;
    return TXT_SYS_RESET_UNKNOWN;
}
static inline const char *sysinfo_flash_vendor_text(void)
{
    const char *v = sysinfo_flash_vendor();
    /* the two words it returns besides a maker's name, which stays */
    if (strcmp(v, "not read") == 0) return TXT_SYS_FLASH_NOT_READ;
    if (strcmp(v, "other") == 0) return TXT_SYS_FLASH_OTHER;
    return v;
}
#endif
