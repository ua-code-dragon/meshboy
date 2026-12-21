#include "adc_sampler.h"
#include <string.h>
#include "board.h"
#include "config.h"
#include "hardware/adc.h"
#include "hardware/sync.h"
#include "pico/time.h"

#define RING 512u /* power of two */
static adc_sample_t s_ring[RING];
static volatile uint32_t s_head, s_tail;
static repeating_timer_t s_timer;
static volatile bool s_running;
static volatile adcs_stats_t s_st;
static volatile uint64_t s_last_t;
static volatile uint16_t s_vbat, s_temp;
static uint32_t s_period_us;
static uint32_t s_aux_div;

static uint16_t read_ch(uint ch)
{
    adc_select_input(ch);
    return adc_read();
}

static bool timer_cb(repeating_timer_t *rt)
{
    (void)rt;
    uint64_t now = time_us_64();
    if (s_last_t) {
        uint32_t dt = (uint32_t)(now - s_last_t);
        if (dt < s_st.min_interval_us) s_st.min_interval_us = dt;
        if (dt > s_st.max_interval_us) s_st.max_interval_us = dt;
        if (dt > s_period_us + s_period_us / 2u) {
            s_st.late++;
            uint32_t periods = (dt + s_period_us / 2u) / s_period_us;
            if (periods > 1u) s_st.missed_periods += periods - 1u;
        }
    }
    s_last_t = now;
    adc_sample_t smp;
    smp.t_us = now;
    smp.raw[0] = read_ch(ADC_CH_ADKEY1);
    smp.raw[1] = CFG_ADKEY2_ENABLED ? read_ch(ADC_CH_ADKEY2) : 0;
    if (++s_aux_div >= 200u) {
        s_aux_div = 0;
        (void)read_ch(ADC_CH_VBAT); /* discard first conversion after mux change */
        s_vbat = adc_read();       /* (100K/100K divider = 50K source impedance) */
        (void)read_ch(ADC_CH_TEMP);
        s_temp = adc_read();
        adc_select_input(ADC_CH_ADKEY1); /* let the mux settle until next sample */
    }
    uint32_t head = s_head;
    if (head - s_tail >= RING) {
        s_st.dropped++;
    } else {
        s_ring[head & (RING - 1u)] = smp;
        __dmb();
        s_head = head + 1u;
    }
    s_st.total++;
    return s_running;
}

void adcs_init(void)
{
    adc_init();
    adc_gpio_init(PIN_ADKEY1);
#if CFG_ADKEY2_ENABLED
    adc_gpio_init(PIN_ADKEY2);
#endif
    adc_gpio_init(PIN_VBAT_SENSE);
    adc_set_temp_sensor_enabled(true);
    adc_set_clkdiv(0); /* free-running clock 48 MHz -> 2 us per conversion */
    adc_select_input(ADC_CH_ADKEY1);
}

void adcs_reset_stats(void)
{
    uint32_t irq = save_and_disable_interrupts();
    uint32_t rate = s_st.rate_hz;
    memset((void *)&s_st, 0, sizeof(s_st));
    s_st.rate_hz = rate;
    s_st.min_interval_us = 0xFFFFFFFFu;
    s_last_t = 0;
    restore_interrupts(irq);
}

bool adcs_start(uint32_t rate_hz)
{
    if (s_running) {
        adcs_stop();
    }
    if (rate_hz < 10 || rate_hz > 2000) {
        return false;
    }
    s_period_us = 1000000u / rate_hz;
    s_st.rate_hz = rate_hz;
    adcs_reset_stats();
    s_head = s_tail = 0;
    s_running = true;
    /* negative delay: fixed rate between callback starts */
    if (!add_repeating_timer_us(-(int64_t)s_period_us, timer_cb, NULL, &s_timer)) {
        s_running = false;
        return false;
    }
    return true;
}

void adcs_stop(void)
{
    s_running = false;
    cancel_repeating_timer(&s_timer);
}

bool adcs_running(void)
{
    return s_running;
}

bool adcs_pop(adc_sample_t *s)
{
    uint32_t tail = s_tail;
    if (tail == s_head) {
        return false;
    }
    __dmb();
    *s = s_ring[tail & (RING - 1u)];
    s_tail = tail + 1u;
    return true;
}

uint32_t adcs_pending(void)
{
    return s_head - s_tail;
}

void adcs_get_stats(adcs_stats_t *st)
{
    uint32_t irq = save_and_disable_interrupts();
    memcpy(st, (const void *)&s_st, sizeof(*st));
    restore_interrupts(irq);
}

uint16_t adcs_vbat_raw(void) { return s_vbat; }
uint16_t adcs_temp_raw(void) { return s_temp; }
bool adcs_ch1_enabled(void) { return CFG_ADKEY2_ENABLED != 0; }
