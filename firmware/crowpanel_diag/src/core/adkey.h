#ifndef ADKEY_H
#define ADKEY_H
/*
 * Hardware-independent AD KEY (single analog output, five buttons) logic:
 * capture pooling, classifier derivation, runtime classification with
 * hysteresis + time debounce, a separate repeat layer, and validation
 * bookkeeping (confusion matrix). No hard-coded voltages: every boundary is
 * derived from measured distributions.
 *
 * States: 0 = RELEASED, 1..5 = the five physical buttons (operator-labelled).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "stats.h"

#define ADK_NSTATES   6
#define ADK_NKEYS     5
#define ADK_RELEASED  0
#define ADK_UNKNOWN   0xFE
#define ADK_NONE      0xFF
#define ADK_MAX_CAPS  5
#define ADK_CODE_MAX  4095
#define ADK_CAL_SCHEMA 1

typedef enum {
    ADK_OK = 0,
    ADK_ERR_NOT_DERIVED,
    ADK_ERR_MISSING_CAPTURES,
    ADK_ERR_TOO_FEW_SAMPLES,
    ADK_ERR_OVERLAP,
    ADK_ERR_GAP_TOO_SMALL,
} adk_result_t;

typedef struct {
    stats_summary_t s[ADK_NSTATES][ADK_MAX_CAPS];
    uint16_t capture_id[ADK_NSTATES][ADK_MAX_CAPS];
    uint8_t n[ADK_NSTATES];
} adk_capture_set_t;

typedef struct {
    uint8_t min_captures;      /* per state, e.g. 3 */
    uint16_t min_samples;      /* per capture, e.g. 400 */
    uint16_t min_gap_codes;    /* absolute minimum gap between neighbours */
    float gap_sigma_k;         /* gap must also be >= k * (std_a + std_b) */
    uint16_t hyst_max;         /* hysteresis upper bound (codes) */
    uint16_t outer_margin_min; /* minimum margin outside the extreme states */
} adk_derive_params_t;

typedef struct {
    float center;              /* median of capture medians */
    float std;                 /* pooled standard deviation */
    uint16_t obs_min, obs_max; /* over all accepted captures */
    uint16_t obs_p01, obs_p99;
    uint16_t acc_lo, acc_hi;   /* acceptance window (inclusive) */
    uint32_t n_samples;
    uint8_t n_captures;
    uint8_t label;             /* index into adk_label_name() */
    uint8_t pad[2];
} adk_state_cal_t;

/* Plain-old-data: stored in flash verbatim (persist layer adds header+CRC). */
typedef struct {
    uint16_t schema;
    uint8_t gpio, channel;
    uint8_t resolution_bits, filter_win, n_states, valid;
    uint16_t rate_hz, debounce_ms, hyst_codes, unknown_timeout_ms;
    uint16_t settle_ms, vref_mv;
    uint8_t vref_measured;     /* 0 = nominal/assumed, 1 = operator-measured */
    uint8_t supply_id;         /* index into adk_supply_name() */
    uint8_t result;            /* adk_result_t */
    uint8_t bad_a, bad_b;      /* states involved in a failure, ADK_NONE if n/a */
    uint8_t order[ADK_NSTATES];/* states sorted by ascending center */
    uint8_t pad[3];
    uint16_t boundary[ADK_NSTATES - 1]; /* midpoints between sorted neighbours */
    adk_state_cal_t st[ADK_NSTATES];
    char build_id[32];
} adk_cal_t;

const char *adk_result_name(adk_result_t r);
const char *adk_label_name(uint8_t idx);
uint8_t adk_label_count(void);
const char *adk_supply_name(uint8_t idx);
uint8_t adk_supply_count(void);
/* Label of a state (or "UNKNOWN"/"NONE") using the calibration's labels. */
const char *adk_state_label(const adk_cal_t *cal, uint8_t state);
/* The same for the screen, in the language of the build (lang/lang.h). The
 * functions above stay English: exports, reports and the USB console use them.
 * Button labels (K1, SW1, UP, ...) name what is printed on the module and are
 * the same in every language. */
const char *adk_result_text(adk_result_t r);
const char *adk_supply_text(uint8_t idx);
const char *adk_state_text(const adk_cal_t *cal, uint8_t state);

void adk_capture_set_clear(adk_capture_set_t *cs);
bool adk_capture_add(adk_capture_set_t *cs, uint8_t state, uint16_t capture_id,
                     const stats_summary_t *s);

void adk_default_params(adk_derive_params_t *p);
/* Fills st[], order[], boundary[], hyst_codes, valid, result, bad_a/bad_b.
 * Metadata fields (gpio, rates, labels in st[].label, ...) must be set by the
 * caller beforehand and are preserved. */
adk_result_t adk_derive(const adk_capture_set_t *cs, const adk_derive_params_t *p,
                        adk_cal_t *cal);

/* Classify one code. If `stable` is a valid state, its window is widened by
 * the hysteresis so that small excursions do not leave the current state. */
uint8_t adk_classify_instant(const adk_cal_t *cal, uint16_t code, uint8_t stable);

/* ---- runtime classifier with time debounce ----------------------------- */
typedef enum {
    ADK_EV_PRESS = 1,
    ADK_EV_RELEASE,
    ADK_EV_REPEAT,
    ADK_EV_UNKNOWN_FAULT, /* value stayed outside every window too long */
} adk_ev_type_t;

typedef struct {
    adk_ev_type_t type;
    uint8_t state;        /* key for PRESS/RELEASE/REPEAT */
    uint64_t t_us;        /* sample time that completed the transition */
    uint32_t latency_us;  /* first departing sample -> stable transition */
} adk_event_t;

typedef struct {
    const adk_cal_t *cal;
    uint8_t stable;
    uint8_t candidate;
    uint64_t candidate_since_us;
    uint64_t depart_us;   /* 0 = currently at stable */
    uint32_t debounce_us;
    uint32_t unknown_timeout_us;
    uint32_t transitions;
} adk_classifier_t;

void adk_classifier_init(adk_classifier_t *c, const adk_cal_t *cal);
/* Feed one (filtered) sample; returns number of events written (0..2). */
int adk_classifier_feed(adk_classifier_t *c, uint16_t code, uint64_t t_us,
                        adk_event_t *ev, int max_ev);

/* ---- navigation repeat layer (separate from classification) ------------- */
typedef struct {
    uint32_t delay_us, interval_us;
    uint8_t key;          /* ADK_NONE when idle */
    uint64_t next_us;
} adk_repeat_t;
void adk_repeat_init(adk_repeat_t *r, uint32_t delay_ms, uint32_t interval_ms);
void adk_repeat_on_event(adk_repeat_t *r, const adk_event_t *e);
/* Returns true and fills *out when a REPEAT is due at time now_us. */
bool adk_repeat_poll(adk_repeat_t *r, uint64_t now_us, adk_event_t *out);

/* ---- validation (prompted presses, confusion matrix) -------------------- */
#define ADKV_MAX_PROMPTS (ADK_NKEYS * 40)
#define ADKV_COL_MISS ADK_NSTATES /* confusion column for "no press" */

typedef enum {
    ADKV_IDLE = 0,
    ADKV_PROMPT,          /* waiting for press of prompts[idx] */
    ADKV_WAIT_RELEASE,    /* got a press; waiting for release before next prompt */
    ADKV_RELEASED_PERIOD, /* hands off, count extra events */
    ADKV_DONE,
} adkv_phase_t;

typedef struct {
    adkv_phase_t phase;
    uint8_t prompts[ADKV_MAX_PROMPTS];
    uint16_t n_prompts, idx;
    uint8_t per_key;
    uint32_t prompt_timeout_us, released_period_us;
    uint64_t phase_start_us;
    uint8_t pressed_state;                         /* first press of current prompt */
    uint16_t confusion[ADK_NSTATES][ADK_NSTATES + 1]; /* [true][pred or MISS] */
    uint16_t recognized[ADK_NSTATES], wrong[ADK_NSTATES], missed[ADK_NSTATES];
    uint16_t extra_events, released_extra, unknown_faults;
    uint64_t latency_sum_us[ADK_NSTATES];
    uint32_t latency_max_us[ADK_NSTATES];
    uint16_t latency_n[ADK_NSTATES];
} adk_validation_t;

void adkv_start(adk_validation_t *v, uint8_t per_key, uint32_t seed,
                uint32_t prompt_timeout_ms, uint32_t released_period_ms, uint64_t now_us);
void adkv_on_event(adk_validation_t *v, const adk_event_t *e, uint64_t now_us);
/* Operator skip / timeouts. Call regularly. */
void adkv_tick(adk_validation_t *v, uint64_t now_us);
void adkv_skip(adk_validation_t *v, uint64_t now_us);
uint8_t adkv_current_prompt(const adk_validation_t *v);
bool adkv_passed(const adk_validation_t *v);

/* ---- reports ------------------------------------------------------------ */
/* Each returns the number of characters written (excluding NUL), truncated
 * safely to cap. */
size_t adk_cal_to_json(const adk_cal_t *cal, uint32_t integrity_crc, char *out, size_t cap);
size_t adk_cal_to_c(const adk_cal_t *cal, char *out, size_t cap);
/* CRC-32 over the calibration struct (the "integrity" field of exports). */
uint32_t adk_cal_crc(const adk_cal_t *cal);
#endif
