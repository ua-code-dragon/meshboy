#ifndef SDCHECK_H
#define SDCHECK_H
/*
 * Non-destructive SD integrity check as a stepwise state machine over an
 * abstract file API (so it is unit-testable on the host with fault
 * injection). Each sdc_step() call does at most one bounded unit of I/O
 * (one chunk), so the GUI stays responsive.
 *
 * File content is a deterministic function of (seed, offset):
 *   bytes [0, 32): header "PBDIAG-SDTEST-V1" + seed + total size (LE) + pad
 *   bytes [32, total): splitmix32(seed ^ word_index) little-endian words
 * Verification independently regenerates the expected bytes, compares them
 * byte-by-byte, and also compares the CRC-32 of the data read with the CRC-32
 * computed while writing, plus the file size reported by the filesystem.
 */
#include <stdbool.h>
#include <stdint.h>

#define SDC_HEADER_LEN 32
#define SDC_MAGIC "PBDIAG-SDTEST-V1" /* 16 bytes, no NUL stored */

typedef struct {
    /* All return 0 on success, non-zero error code on failure. */
    int (*open_new)(void *ctx, const char *path);  /* must fail if file exists */
    int (*open_read)(void *ctx, const char *path);
    int (*write)(void *ctx, const void *buf, uint32_t len, uint32_t *written);
    int (*read)(void *ctx, void *buf, uint32_t len, uint32_t *got);
    int (*sync)(void *ctx);
    int (*close)(void *ctx);
    int (*remount)(void *ctx);                     /* drop caches between write and verify */
    int (*size)(void *ctx, uint32_t *size);
    void *ctx;
} sdc_io_t;

typedef enum {
    SDC_IDLE = 0,
    SDC_OPEN_W,
    SDC_WRITE,
    SDC_SYNC,
    SDC_CLOSE_W,
    SDC_REMOUNT,
    SDC_OPEN_R,
    SDC_SIZE,
    SDC_READ,
    SDC_CLOSE_R,
    SDC_DONE,
    SDC_FAILED,
    SDC_CANCELLED,
} sdc_stage_t;

typedef struct {
    sdc_io_t io;
    char path[48];
    uint32_t seed, total, chunk;
    sdc_stage_t stage;
    sdc_stage_t failed_stage;
    int err;
    bool file_open;
    uint32_t written, verified;
    uint32_t crc_write, crc_read;
    uint32_t size_reported;
    bool mismatch;
    uint32_t mismatch_offset;
    uint8_t mismatch_expected, mismatch_got;
    uint64_t t_start_us, t_write_end_us, t_read_start_us, t_end_us;
    uint8_t *buf;     /* chunk-sized scratch for data */
    uint8_t *expect;  /* chunk-sized scratch for expected data */
} sdc_job_t;

/* English stage name for the USB console and the reports */
const char *sdc_stage_name(sdc_stage_t s);
/* the stage in the language of the screen (lang/lang.h) */
const char *sdc_stage_text(sdc_stage_t s);
/* Fill buf with the expected file bytes for [offset, offset+len). */
void sdc_fill(uint32_t seed, uint32_t total, uint32_t offset, uint8_t *buf, uint32_t len);
/* True if buf (>= 32 bytes) starts with a header written by this firmware. */
bool sdc_is_our_header(const uint8_t *buf, uint32_t len);

void sdc_begin(sdc_job_t *j, const sdc_io_t *io, const char *path, uint32_t seed, uint32_t total,
               uint32_t chunk, uint8_t *buf, uint8_t *expect, uint64_t now_us);
/* Advance by one unit of work. Returns the new stage. */
sdc_stage_t sdc_step(sdc_job_t *j, uint64_t now_us);
/* Abort: closes the file if open. The partial file is left for explicit cleanup. */
void sdc_cancel(sdc_job_t *j, uint64_t now_us);
bool sdc_busy(const sdc_job_t *j);
bool sdc_passed(const sdc_job_t *j);
#endif
