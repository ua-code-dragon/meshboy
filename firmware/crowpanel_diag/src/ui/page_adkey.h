#ifndef PAGE_ADKEY_H
#define PAGE_ADKEY_H
#include <stdbool.h>
#include <stdint.h>
#include "core/adkey.h"

typedef struct {
    uint32_t t_us;      /* low 32 bits of time_us_64() (wraps every 71.6 min) */
    uint16_t raw, filt; /* 12-bit codes */
    uint8_t ch;         /* ADC channel */
    uint8_t prompted;   /* state the operator was asked to hold, ADK_NONE if none */
    uint8_t predicted;  /* classifier stable state (ADK_UNKNOWN / ADK_NONE) */
    uint8_t capture;    /* capture id (low 8 bits), 0xFF outside captures */
} adk_log_t;

typedef struct {
    uint32_t presses, releases, repeats, unknown_faults;
} adk_counts_t;

void adk_rt_init(void);
void adk_rt_service(uint64_t now_us);
/* Calibration state, e.g. "ADC0 VALID (saved)": _name() in English for the
 * report and USB, _text() in the language of the screen (lang/lang.h) for
 * the pages (splash, status, AD KEY). */
const char *adk_rt_cal_state_name(void);
const char *adk_rt_cal_state_text(void);
int adk_rt_erase_saved(void);
uint8_t adk_rt_channel(void);
const adk_cal_t *adk_rt_cal(void);
const adk_capture_set_t *adk_rt_captures(void);
const adk_capture_set_t *adk_rt_compare_captures(void);
const adk_validation_t *adk_rt_validation(void);
const adk_counts_t *adk_rt_counts(void);
uint32_t adk_rt_log_count(void);
uint32_t adk_rt_log_dropped(void);
const adk_log_t *adk_rt_log_get(uint32_t i);
const char *adk_rt_interference_summary(void); /* English, for the report */
uint16_t adk_rt_last_filtered(void);
/* For other pages (e.g. the game): debounced key state of the active channel.
 * adk_rt_held() = 1..5 while a key is stably pressed, 0 when released,
 * unknown or not calibrated. adk_rt_key_presses(k) counts PRESS events of
 * key k since boot (compare two readings to detect a new press). */
bool adk_rt_ready(void);
uint8_t adk_rt_held(void);
uint32_t adk_rt_key_presses(uint8_t key);
#endif
