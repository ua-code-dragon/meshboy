#include "sdcheck.h"
#include <string.h>
#include "crc32.h"
#include "lang/lang.h"

static const char *const k_stage_names[] = {
    "IDLE", "OPEN_W", "WRITE", "SYNC", "CLOSE_W", "REMOUNT", "OPEN_R",
    "SIZE", "READ", "CLOSE_R", "DONE", "FAILED", "CANCELLED",
};

const char *sdc_stage_name(sdc_stage_t s)
{
    return ((unsigned)s < sizeof(k_stage_names) / sizeof(k_stage_names[0])) ? k_stage_names[s]
                                                                          : "?";
}

const char *sdc_stage_text(sdc_stage_t s)
{
    static const char *const k_text[] = {
        TXT_SD_STAGE_IDLE,    TXT_SD_STAGE_OPEN_W, TXT_SD_STAGE_WRITE,  TXT_SD_STAGE_SYNC,
        TXT_SD_STAGE_CLOSE_W, TXT_SD_STAGE_REMOUNT, TXT_SD_STAGE_OPEN_R, TXT_SD_STAGE_SIZE,
        TXT_SD_STAGE_READ,    TXT_SD_STAGE_CLOSE_R, TXT_SD_STAGE_DONE,  TXT_SD_STAGE_FAILED,
        TXT_SD_STAGE_CANCELLED,
    };
    return ((unsigned)s < sizeof(k_text) / sizeof(k_text[0])) ? k_text[s] : "?";
}

static uint32_t splitmix32(uint32_t x)
{
    x += 0x9E3779B9u;
    x ^= x >> 16;
    x *= 0x21F0AAADu;
    x ^= x >> 15;
    x *= 0x735A2D97u;
    x ^= x >> 15;
    return x;
}

static uint8_t expected_byte(uint32_t seed, uint32_t total, uint32_t off)
{
    if (off < SDC_HEADER_LEN) {
        if (off < 16) {
            return (uint8_t)SDC_MAGIC[off];
        }
        if (off < 20) {
            return (uint8_t)(seed >> (8 * (off - 16)));
        }
        if (off < 24) {
            return (uint8_t)(total >> (8 * (off - 20)));
        }
        return 0;
    }
    uint32_t w = splitmix32(seed ^ (off >> 2));
    return (uint8_t)(w >> (8 * (off & 3u)));
}

void sdc_fill(uint32_t seed, uint32_t total, uint32_t offset, uint8_t *buf, uint32_t len)
{
    uint32_t i = 0;
    /* slow path for header and unaligned head */
    while (i < len && (offset + i < SDC_HEADER_LEN || ((offset + i) & 3u) != 0)) {
        buf[i] = expected_byte(seed, total, offset + i);
        i++;
    }
    /* fast path: whole words */
    while (i + 4 <= len) {
        uint32_t w = splitmix32(seed ^ ((offset + i) >> 2));
        buf[i] = (uint8_t)w;
        buf[i + 1] = (uint8_t)(w >> 8);
        buf[i + 2] = (uint8_t)(w >> 16);
        buf[i + 3] = (uint8_t)(w >> 24);
        i += 4;
    }
    while (i < len) {
        buf[i] = expected_byte(seed, total, offset + i);
        i++;
    }
}

bool sdc_is_our_header(const uint8_t *buf, uint32_t len)
{
    return len >= SDC_HEADER_LEN && memcmp(buf, SDC_MAGIC, 16) == 0;
}

void sdc_begin(sdc_job_t *j, const sdc_io_t *io, const char *path, uint32_t seed, uint32_t total,
               uint32_t chunk, uint8_t *buf, uint8_t *expect, uint64_t now_us)
{
    memset(j, 0, sizeof(*j));
    j->io = *io;
    strncpy(j->path, path, sizeof(j->path) - 1);
    j->seed = seed;
    j->total = (total < SDC_HEADER_LEN) ? SDC_HEADER_LEN : total;
    j->chunk = chunk;
    j->buf = buf;
    j->expect = expect;
    j->stage = SDC_OPEN_W;
    j->t_start_us = now_us;
}

static sdc_stage_t fail(sdc_job_t *j, int err, uint64_t now_us)
{
    j->failed_stage = j->stage;
    j->err = err ? err : -1;
    if (j->file_open) {
        j->io.close(j->io.ctx);
        j->file_open = false;
    }
    j->stage = SDC_FAILED;
    j->t_end_us = now_us;
    return j->stage;
}

sdc_stage_t sdc_step(sdc_job_t *j, uint64_t now_us)
{
    int rc;
    switch (j->stage) {
    case SDC_OPEN_W:
        rc = j->io.open_new(j->io.ctx, j->path);
        if (rc) return fail(j, rc, now_us);
        j->file_open = true;
        j->stage = SDC_WRITE;
        break;
    case SDC_WRITE: {
        uint32_t n = j->total - j->written;
        if (n > j->chunk) n = j->chunk;
        sdc_fill(j->seed, j->total, j->written, j->buf, n);
        uint32_t wr = 0;
        rc = j->io.write(j->io.ctx, j->buf, n, &wr);
        if (rc) return fail(j, rc, now_us);
        if (wr != n) return fail(j, -2 /* short write, e.g. disk full */, now_us);
        j->crc_write = crc32_update(j->crc_write, j->buf, n);
        j->written += n;
        if (j->written >= j->total) j->stage = SDC_SYNC;
        break;
    }
    case SDC_SYNC:
        rc = j->io.sync(j->io.ctx);
        if (rc) return fail(j, rc, now_us);
        j->stage = SDC_CLOSE_W;
        break;
    case SDC_CLOSE_W:
        rc = j->io.close(j->io.ctx);
        j->file_open = false;
        if (rc) return fail(j, rc, now_us);
        j->t_write_end_us = now_us;
        j->stage = SDC_REMOUNT;
        break;
    case SDC_REMOUNT:
        rc = j->io.remount(j->io.ctx);
        if (rc) return fail(j, rc, now_us);
        j->stage = SDC_OPEN_R;
        break;
    case SDC_OPEN_R:
        rc = j->io.open_read(j->io.ctx, j->path);
        if (rc) return fail(j, rc, now_us);
        j->file_open = true;
        j->t_read_start_us = now_us;
        j->stage = SDC_SIZE;
        break;
    case SDC_SIZE:
        rc = j->io.size(j->io.ctx, &j->size_reported);
        if (rc) return fail(j, rc, now_us);
        if (j->size_reported != j->total) return fail(j, -3 /* size mismatch */, now_us);
        j->stage = SDC_READ;
        break;
    case SDC_READ: {
        uint32_t n = j->total - j->verified;
        if (n > j->chunk) n = j->chunk;
        uint32_t got = 0;
        rc = j->io.read(j->io.ctx, j->buf, n, &got);
        if (rc) return fail(j, rc, now_us);
        if (got != n) return fail(j, -4 /* short read */, now_us);
        sdc_fill(j->seed, j->total, j->verified, j->expect, n);
        j->crc_read = crc32_update(j->crc_read, j->buf, n);
        if (memcmp(j->buf, j->expect, n) != 0) {
            for (uint32_t i = 0; i < n; i++) {
                if (j->buf[i] != j->expect[i]) {
                    j->mismatch = true;
                    j->mismatch_offset = j->verified + i;
                    j->mismatch_expected = j->expect[i];
                    j->mismatch_got = j->buf[i];
                    break;
                }
            }
            return fail(j, -5 /* data mismatch */, now_us);
        }
        j->verified += n;
        if (j->verified >= j->total) j->stage = SDC_CLOSE_R;
        break;
    }
    case SDC_CLOSE_R:
        rc = j->io.close(j->io.ctx);
        j->file_open = false;
        if (rc) return fail(j, rc, now_us);
        if (j->crc_read != j->crc_write) return fail(j, -6 /* checksum mismatch */, now_us);
        j->stage = SDC_DONE;
        j->t_end_us = now_us;
        break;
    default:
        break;
    }
    return j->stage;
}

void sdc_cancel(sdc_job_t *j, uint64_t now_us)
{
    if (!sdc_busy(j)) {
        return;
    }
    if (j->file_open) {
        j->io.close(j->io.ctx);
        j->file_open = false;
    }
    j->failed_stage = j->stage;
    j->stage = SDC_CANCELLED;
    j->t_end_us = now_us;
}

bool sdc_busy(const sdc_job_t *j)
{
    return j->stage != SDC_IDLE && j->stage != SDC_DONE && j->stage != SDC_FAILED &&
           j->stage != SDC_CANCELLED;
}

bool sdc_passed(const sdc_job_t *j)
{
    return j->stage == SDC_DONE && !j->mismatch && j->verified == j->total &&
           j->written == j->total && j->crc_read == j->crc_write && j->size_reported == j->total;
}
