#ifndef STATS_H
#define STATS_H
/*
 * Descriptive statistics for 12-bit ADC codes.
 * Definitions (documented in README "Statistics"):
 *  - mean / std: population mean and standard deviation (divide by n).
 *  - median: average of the two middle values for even n.
 *  - p01 / p99: nearest-rank percentiles on the sorted sample,
 *    rank = ceil(p/100 * n), index = rank - 1 (clamped to [0, n-1]).
 *  - clip: samples <= clip_lo or >= clip_hi (rail proximity).
 */
#include <stdint.h>

typedef struct {
    uint32_t n;
    uint16_t min, max;
    uint16_t p01, p99;
    float mean;
    float std;
    float median;
    uint32_t clip;
} stats_summary_t;

/* scratch must hold n entries; samples is not modified. */
void stats_compute_u16(const uint16_t *samples, uint32_t n, uint16_t *scratch,
                       uint16_t clip_lo, uint16_t clip_hi, stats_summary_t *out);

/* Rolling min/max/mean/std over the last `win` values of a ring buffer.
 * ring has `cap` entries, newest at index (head-1) mod cap, `count` valid. */
void stats_ring_u16(const uint16_t *ring, uint32_t cap, uint32_t head, uint32_t count,
                    uint32_t win, stats_summary_t *out);

/* Streaming median of a small odd window (<= 15). */
typedef struct {
    uint16_t buf[15];
    uint8_t win, n, pos;
} median_filter_t;
void median_filter_init(median_filter_t *f, uint8_t win);
uint16_t median_filter_push(median_filter_t *f, uint16_t v);
#endif
