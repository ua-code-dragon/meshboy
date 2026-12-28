#include "testfw.h"
#include "../src/core/stats.h"

static void test_basic_stats(void)
{
    uint16_t v[10] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    uint16_t scratch[10];
    stats_summary_t s;
    stats_compute_u16(v, 10, scratch, 2, 4093, &s);
    CHECK_EQ_INT(s.n, 10);
    CHECK_EQ_INT(s.min, 10);
    CHECK_EQ_INT(s.max, 100);
    CHECK_NEAR(s.mean, 55.0, 1e-4);
    CHECK_NEAR(s.std, 28.7228, 1e-3); /* population std */
    CHECK_NEAR(s.median, 55.0, 1e-4);
    CHECK_EQ_INT(s.p01, 10);  /* rank ceil(0.1) = 1 */
    CHECK_EQ_INT(s.p99, 100); /* rank ceil(9.9) = 10 */
    CHECK_EQ_INT(s.clip, 0);
    /* odd n, unsorted input, clipping */
    uint16_t w[5] = {4095, 0, 7, 5, 6};
    stats_compute_u16(w, 5, scratch, 2, 4093, &s);
    CHECK_NEAR(s.median, 6.0, 1e-6);
    CHECK_EQ_INT(s.clip, 2);
    CHECK_EQ_INT(w[0], 4095); /* input untouched */
    /* percentiles on 400 samples 0..399 */
    static uint16_t big[400], sc[400];
    for (int i = 0; i < 400; i++) big[i] = (uint16_t)(399 - i);
    stats_compute_u16(big, 400, sc, 0, 4095, &s);
    CHECK_EQ_INT(s.p01, 3);   /* rank 4 -> value 3 */
    CHECK_EQ_INT(s.p99, 395); /* rank 396 -> value 395 */
    CHECK_NEAR(s.median, 199.5, 1e-4);
}

static void test_median_filter(void)
{
    median_filter_t f;
    median_filter_init(&f, 5);
    uint16_t in[] = {100, 100, 4000, 100, 100, 100, 0, 100};
    uint16_t out = 0;
    for (unsigned i = 0; i < sizeof(in) / sizeof(in[0]); i++) out = median_filter_push(&f, in[i]);
    CHECK_EQ_INT(out, 100); /* single spikes rejected */
    median_filter_init(&f, 4);
    CHECK_EQ_INT(f.win, 5); /* forced odd */
}

static void test_ring_stats(void)
{
    uint16_t ring[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    stats_summary_t s;
    stats_ring_u16(ring, 8, 3, 8, 3, &s); /* newest: idx 2,1,0 -> 3,2,1 */
    CHECK_EQ_INT(s.n, 3);
    CHECK_EQ_INT(s.min, 1);
    CHECK_EQ_INT(s.max, 3);
    CHECK_NEAR(s.mean, 2.0, 1e-6);
}

void suite_stats(void)
{
    RUN(test_basic_stats);
    RUN(test_median_filter);
    RUN(test_ring_stats);
}
