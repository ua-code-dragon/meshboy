/* SD integrity state machine against a RAM mock file system with fault injection. */
#include "testfw.h"
#include "../src/core/crc32.h"
#include "../src/core/sdcheck.h"

typedef struct {
    uint8_t data[300 * 1024];
    uint32_t size, pos;
    int exists, open;
    /* fault injection */
    int fail_open_new, fail_write_at_call, short_write_at_call, fail_sync, fail_remount;
    int corrupt_offset, extra_size, short_read_at_call, fail_close;
    int write_calls, read_calls;
} mockfs_t;

static int m_open_new(void *c, const char *p) { mockfs_t *m = c; (void)p;
    if (m->fail_open_new || m->exists) return 8; m->exists = 1; m->open = 1; m->size = 0; m->pos = 0; return 0; }
static int m_open_read(void *c, const char *p) { mockfs_t *m = c; (void)p;
    if (!m->exists) return 4; m->open = 1; m->pos = 0; return 0; }
static int m_write(void *c, const void *b, uint32_t n, uint32_t *w) { mockfs_t *m = c;
    m->write_calls++;
    if (m->fail_write_at_call == m->write_calls) return 1;
    uint32_t k = (m->short_write_at_call == m->write_calls) ? n / 2 : n;
    memcpy(m->data + m->pos, b, k); m->pos += k; if (m->pos > m->size) m->size = m->pos; *w = k; return 0; }
static int m_read(void *c, void *b, uint32_t n, uint32_t *g) { mockfs_t *m = c;
    m->read_calls++;
    uint32_t k = n;
    if (m->pos + k > m->size) k = m->size - m->pos;
    if (m->short_read_at_call == m->read_calls) k /= 2;
    memcpy(b, m->data + m->pos, k);
    if (m->corrupt_offset >= 0 && (uint32_t)m->corrupt_offset >= m->pos && (uint32_t)m->corrupt_offset < m->pos + k)
        ((uint8_t *)b)[m->corrupt_offset - m->pos] ^= 0x10;
    m->pos += k; *g = k; return 0; }
static int m_sync(void *c) { mockfs_t *m = c; return m->fail_sync ? 1 : 0; }
static int m_close(void *c) { mockfs_t *m = c; m->open = 0; return m->fail_close ? 1 : 0; }
static int m_remount(void *c) { mockfs_t *m = c; return m->fail_remount ? 3 : 0; }
static int m_size(void *c, uint32_t *s) { mockfs_t *m = c; *s = m->size + (uint32_t)m->extra_size; return 0; }

static mockfs_t g_m;
static uint8_t g_buf[4096], g_exp[4096];

static sdc_job_t run(mockfs_t *m, uint32_t total, int cancel_after)
{
    sdc_io_t io = {m_open_new, m_open_read, m_write, m_read, m_sync, m_close, m_remount, m_size, m};
    sdc_job_t j;
    sdc_begin(&j, &io, "/PBDIAG/T0001.BIN", 0xC0FFEEu, total, 4096, g_buf, g_exp, 0);
    int steps = 0;
    while (sdc_busy(&j) && steps < 10000) {
        sdc_step(&j, (uint64_t)steps * 1000);
        steps++;
        if (cancel_after && steps == cancel_after) sdc_cancel(&j, 1);
    }
    return j;
}

static void reset_mock(void) { memset(&g_m, 0, sizeof(g_m)); g_m.corrupt_offset = -1; }

static void test_generator(void)
{
    uint8_t a[100], b[100];
    sdc_fill(1, 1000, 0, a, 100);
    CHECK(sdc_is_our_header(a, 100));
    sdc_fill(1, 1000, 37, b, 50); /* unaligned window matches full buffer */
    CHECK(memcmp(a + 37, b, 50) == 0);
    sdc_fill(2, 1000, 0, b, 100);
    CHECK(memcmp(a + 32, b + 32, 68) != 0); /* seed matters */
    CHECK(!sdc_is_our_header((const uint8_t *)"hello world, this is not our file!!", 35));
}

static void test_pass(void)
{
    reset_mock();
    sdc_job_t j = run(&g_m, 256 * 1024, 0);
    CHECK_EQ_INT(j.stage, SDC_DONE);
    CHECK(sdc_passed(&j));
    CHECK_EQ_INT(j.written, 256 * 1024);
    CHECK_EQ_INT(j.verified, 256 * 1024);
    CHECK_EQ_INT(j.crc_write, crc32_update(0, g_m.data, 256 * 1024));
    CHECK(!g_m.open);
    /* odd size not multiple of chunk */
    reset_mock();
    j = run(&g_m, 10001, 0);
    CHECK(sdc_passed(&j));
}

static void test_faults(void)
{
    sdc_job_t j;
    reset_mock(); g_m.exists = 1;                 /* collision: never overwrite */
    j = run(&g_m, 8192, 0);
    CHECK(j.stage == SDC_FAILED && j.failed_stage == SDC_OPEN_W);
    reset_mock(); g_m.fail_write_at_call = 3;
    j = run(&g_m, 64 * 1024, 0);
    CHECK(j.stage == SDC_FAILED && j.failed_stage == SDC_WRITE && j.written == 8192);
    CHECK(!g_m.open);                             /* file closed after failure */
    reset_mock(); g_m.short_write_at_call = 2;     /* disk full */
    j = run(&g_m, 64 * 1024, 0);
    CHECK(j.stage == SDC_FAILED && j.failed_stage == SDC_WRITE && j.err == -2);
    reset_mock(); g_m.fail_sync = 1;
    j = run(&g_m, 8192, 0);
    CHECK(j.failed_stage == SDC_SYNC);
    reset_mock(); g_m.fail_remount = 1;
    j = run(&g_m, 8192, 0);
    CHECK(j.failed_stage == SDC_REMOUNT);
    reset_mock(); g_m.extra_size = 1;
    j = run(&g_m, 8192, 0);
    CHECK(j.failed_stage == SDC_SIZE && j.err == -3);
    reset_mock(); g_m.corrupt_offset = 5000;
    j = run(&g_m, 64 * 1024, 0);
    CHECK(j.failed_stage == SDC_READ && j.err == -5 && j.mismatch);
    CHECK_EQ_INT(j.mismatch_offset, 5000);
    CHECK_EQ_INT(j.mismatch_expected ^ j.mismatch_got, 0x10);
    reset_mock(); g_m.short_read_at_call = 2;
    j = run(&g_m, 64 * 1024, 0);
    CHECK(j.failed_stage == SDC_READ && j.err == -4);
    reset_mock();
    j = run(&g_m, 64 * 1024, 5);                  /* user cancel during write */
    CHECK(j.stage == SDC_CANCELLED && !g_m.open);
    CHECK(!sdc_passed(&j));
}

void suite_sdcheck(void)
{
    RUN(test_generator);
    RUN(test_pass);
    RUN(test_faults);
}
