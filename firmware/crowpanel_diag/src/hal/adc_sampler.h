#ifndef ADC_SAMPLER_H
#define ADC_SAMPLER_H
/*
 * Timer-driven ADC acquisition (repeating timer IRQ, fixed rate). The IRQ only
 * converts and pushes {timestamp, raw codes} into a lock-free SPSC ring; all
 * filtering, statistics, drawing and SD writes happen in the main loop.
 * This module is the sole owner of the RP2040 ADC (AD KEY channels, VBAT
 * sense on ADC3 and the internal temperature sensor on ADC4).
 * Resolution: 12 bit, codes 0..4095 (RP2040 SAR ADC, adc_read()).
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t t_us;
    uint16_t raw[2]; /* [0] = ADC0/GP26, [1] = ADC1/GP27 (0 if disabled) */
} adc_sample_t;

typedef struct {
    uint32_t rate_hz;
    uint32_t total;          /* samples acquired */
    uint32_t dropped;        /* ring full: sample discarded */
    uint32_t late;           /* interval > 1.5 periods */
    uint32_t missed_periods; /* whole periods skipped */
    uint32_t min_interval_us, max_interval_us;
} adcs_stats_t;

void adcs_init(void);
bool adcs_start(uint32_t rate_hz);
void adcs_stop(void);
bool adcs_running(void);
bool adcs_pop(adc_sample_t *s);
uint32_t adcs_pending(void);
void adcs_get_stats(adcs_stats_t *st);
void adcs_reset_stats(void);
uint16_t adcs_vbat_raw(void);
uint16_t adcs_temp_raw(void);
bool adcs_ch1_enabled(void);
#endif
