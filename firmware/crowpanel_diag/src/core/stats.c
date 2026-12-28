#include "stats.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int cmp_u16(const void *a, const void *b)
{
    uint16_t x = *(const uint16_t *)a, y = *(const uint16_t *)b;
    return (x > y) - (x < y);
}

static uint32_t rank_index(uint32_t n, uint32_t pct)
{
    /* rank = ceil(pct/100 * n) using integer arithmetic */
    uint32_t rank = (pct * n + 99u) / 100u;
    if (rank < 1u) {
        rank = 1u;
    }
    if (rank > n) {
        rank = n;
    }
    return rank - 1u;
}

void stats_compute_u16(const uint16_t *samples, uint32_t n, uint16_t *scratch,
                       uint16_t clip_lo, uint16_t clip_hi, stats_summary_t *out)
{
    memset(out, 0, sizeof(*out));
    if (n == 0) {
        return;
    }
    double sum = 0.0;
    uint16_t mn = 0xFFFF, mx = 0;
    uint32_t clip = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint16_t v = samples[i];
        sum += v;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
        if (v <= clip_lo || v >= clip_hi) clip++;
    }
    double mean = sum / (double)n;
    double var = 0.0;
    for (uint32_t i = 0; i < n; i++) {
        double d = (double)samples[i] - mean;
        var += d * d;
    }
    var /= (double)n;
    memcpy(scratch, samples, n * sizeof(uint16_t));
    qsort(scratch, n, sizeof(uint16_t), cmp_u16);
    float median;
    if (n & 1u) {
        median = scratch[n / 2u];
    } else {
        median = 0.5f * ((float)scratch[n / 2u - 1u] + (float)scratch[n / 2u]);
    }
    out->n = n;
    out->min = mn;
    out->max = mx;
    out->mean = (float)mean;
    out->std = (float)sqrt(var);
    out->median = median;
    out->p01 = scratch[rank_index(n, 1)];
    out->p99 = scratch[rank_index(n, 99)];
    out->clip = clip;
}

void stats_ring_u16(const uint16_t *ring, uint32_t cap, uint32_t head, uint32_t count,
                    uint32_t win, stats_summary_t *out)
{
    memset(out, 0, sizeof(*out));
    uint32_t n = (count < win) ? count : win;
    if (n == 0 || cap == 0) {
        return;
    }
    double sum = 0.0, sum2 = 0.0;
    uint16_t mn = 0xFFFF, mx = 0;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t idx = (head + cap - 1u - k) % cap;
        uint16_t v = ring[idx];
        sum += v;
        sum2 += (double)v * v;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    }
    double mean = sum / n;
    double var = sum2 / n - mean * mean;
    if (var < 0) {
        var = 0;
    }
    out->n = n;
    out->min = mn;
    out->max = mx;
    out->mean = (float)mean;
    out->std = (float)sqrt(var);
    out->median = (float)mean; /* not computed for rolling window */
}

void median_filter_init(median_filter_t *f, uint8_t win)
{
    memset(f, 0, sizeof(*f));
    if (win < 1) win = 1;
    if (win > 15) win = 15;
    if ((win & 1u) == 0) win++;
    if (win > 15) win = 15;
    f->win = win;
}

uint16_t median_filter_push(median_filter_t *f, uint16_t v)
{
    f->buf[f->pos] = v;
    f->pos = (uint8_t)((f->pos + 1u) % f->win);
    if (f->n < f->win) {
        f->n++;
    }
    uint16_t tmp[15];
    memcpy(tmp, f->buf, f->n * sizeof(uint16_t));
    /* insertion sort (n <= 15) */
    for (uint8_t i = 1; i < f->n; i++) {
        uint16_t x = tmp[i];
        int j = i - 1;
        while (j >= 0 && tmp[j] > x) {
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = x;
    }
    return tmp[f->n / 2u];
}
