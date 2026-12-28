#ifndef PERSIST_H
#define PERSIST_H
/*
 * Explicit-save persistence in the last flash sectors of the 2 MB region
 * (the vendor builds for "Raspberry Pi Pico, 2MB"; the real chip may be
 * larger, see Status page JEDEC ID). Each slot = one 4 KiB sector holding
 * header {magic, version, size, seq, crc32} + payload. Written ONLY after an
 * explicit operator confirmation; never periodically.
 */
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PERSIST_SLOT_TOUCH = 0,  /* flash offset 0x1FF000 */
    PERSIST_SLOT_ADKEY0 = 1, /* 0x1FE000 */
    PERSIST_SLOT_ADKEY1 = 2, /* 0x1FD000 */
    PERSIST_SLOT_GAME = 3,   /* 0x1FC000: SIGNAL RUN key assignment */
} persist_slot_t;
typedef enum { PERSIST_OK = 0, PERSIST_EMPTY, PERSIST_CORRUPT, PERSIST_WRONG_VERSION,
               PERSIST_WRITE_FAILED, PERSIST_VERIFY_FAILED } persist_status_t;

persist_status_t persist_load(persist_slot_t slot, uint32_t magic, uint16_t version, void *out,
                              size_t size, uint32_t *seq);
persist_status_t persist_save(persist_slot_t slot, uint32_t magic, uint16_t version,
                              const void *data, size_t size);
persist_status_t persist_erase(persist_slot_t slot);
/* English, for the USB console */
const char *persist_status_name(persist_status_t s);
uint32_t persist_slot_offset(persist_slot_t slot);

/* The status as the screen shows it (lang/lang.h). Inline, because the host
 * simulations replace persist.c. */
#include "lang/lang.h"
static inline const char *persist_status_text(persist_status_t s)
{
    switch (s) {
    case PERSIST_OK: return TXT_SYS_PERSIST_OK;
    case PERSIST_EMPTY: return TXT_SYS_PERSIST_EMPTY;
    case PERSIST_CORRUPT: return TXT_SYS_PERSIST_CORRUPT;
    case PERSIST_WRONG_VERSION: return TXT_SYS_PERSIST_WRONG_VERSION;
    case PERSIST_WRITE_FAILED: return TXT_SYS_PERSIST_WRITE_FAILED;
    case PERSIST_VERIFY_FAILED: return TXT_SYS_PERSIST_VERIFY_FAILED;
    }
    return "?";
}
#endif
