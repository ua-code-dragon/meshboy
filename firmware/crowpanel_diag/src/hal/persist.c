#include "persist.h"
#include <string.h>
#include "core/crc32.h"
#include "hardware/flash.h"
#include "pico/flash.h"

#ifndef PICO_FLASH_SIZE_BYTES
#error "PICO_FLASH_SIZE_BYTES must be defined by the board config"
#endif

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t seq;
    uint32_t crc32;
} persist_hdr_t;

#define SLOT_BYTES FLASH_SECTOR_SIZE
static uint8_t s_page[SLOT_BYTES] __attribute__((aligned(4)));

uint32_t persist_slot_offset(persist_slot_t slot)
{
    return PICO_FLASH_SIZE_BYTES - (uint32_t)(slot + 1u) * SLOT_BYTES;
}

static const uint8_t *slot_ptr(persist_slot_t slot)
{
    return (const uint8_t *)(XIP_BASE + persist_slot_offset(slot));
}

persist_status_t persist_load(persist_slot_t slot, uint32_t magic, uint16_t version, void *out,
                              size_t size, uint32_t *seq)
{
    const uint8_t *p = slot_ptr(slot);
    persist_hdr_t h;
    memcpy(&h, p, sizeof(h));
    if (h.magic == 0xFFFFFFFFu) {
        return PERSIST_EMPTY;
    }
    if (h.magic != magic || h.size != size || size + sizeof(h) > SLOT_BYTES) {
        return PERSIST_CORRUPT;
    }
    if (h.version != version) {
        return PERSIST_WRONG_VERSION;
    }
    if (crc32_update(0, p + sizeof(h), size) != h.crc32) {
        return PERSIST_CORRUPT;
    }
    memcpy(out, p + sizeof(h), size);
    if (seq) {
        *seq = h.seq;
    }
    return PERSIST_OK;
}

typedef struct {
    uint32_t offset;
    const uint8_t *data;
    bool erase_only;
} flash_job_t;

static void __no_inline_not_in_flash_func(do_flash)(void *param)
{
    flash_job_t *j = (flash_job_t *)param;
    flash_range_erase(j->offset, SLOT_BYTES);
    if (!j->erase_only) {
        flash_range_program(j->offset, j->data, SLOT_BYTES);
    }
}

persist_status_t persist_save(persist_slot_t slot, uint32_t magic, uint16_t version,
                              const void *data, size_t size)
{
    if (size + sizeof(persist_hdr_t) > SLOT_BYTES) {
        return PERSIST_WRITE_FAILED;
    }
    persist_hdr_t old;
    memcpy(&old, slot_ptr(slot), sizeof(old));
    persist_hdr_t h = {magic, version, (uint16_t)size,
                       (old.magic == magic) ? old.seq + 1u : 1u,
                       crc32_update(0, data, size)};
    memset(s_page, 0xFF, sizeof(s_page));
    memcpy(s_page, &h, sizeof(h));
    memcpy(s_page + sizeof(h), data, size);
    flash_job_t j = {persist_slot_offset(slot), s_page, false};
    if (flash_safe_execute(do_flash, &j, 1000) != PICO_OK) {
        return PERSIST_WRITE_FAILED;
    }
    if (memcmp(slot_ptr(slot), s_page, sizeof(h) + size) != 0) {
        return PERSIST_VERIFY_FAILED;
    }
    return PERSIST_OK;
}

persist_status_t persist_erase(persist_slot_t slot)
{
    flash_job_t j = {persist_slot_offset(slot), NULL, true};
    if (flash_safe_execute(do_flash, &j, 1000) != PICO_OK) {
        return PERSIST_WRITE_FAILED;
    }
    return PERSIST_OK;
}

const char *persist_status_name(persist_status_t s)
{
    switch (s) {
    case PERSIST_OK: return "OK";
    case PERSIST_EMPTY: return "EMPTY";
    case PERSIST_CORRUPT: return "CORRUPT";
    case PERSIST_WRONG_VERSION: return "WRONG VERSION";
    case PERSIST_WRITE_FAILED: return "WRITE FAILED";
    case PERSIST_VERIFY_FAILED: return "VERIFY FAILED";
    }
    return "?";
}
