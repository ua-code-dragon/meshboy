#include "adkey.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "crc32.h"
#include "lang/lang.h"

static const char *const k_labels[] = {
    "RELEASED", "K1", "K2", "K3", "K4", "K5",
    "SW1", "SW2", "SW3", "SW4", "SW5",
    "UP", "DOWN", "LEFT", "RIGHT", "OK", "SELECT", "BACK",
    "A", "B", "C", "D", "E",
};

static const char *const k_supplies[] = {
    "VCC=CrowPanel 3V3 (J2.16), board on USB-C J14",
    "VCC=CrowPanel 3V3 (J2.16), board on USB-C J15",
    "VCC=CrowPanel 3V3 (J2.16), other approved supply",
};

const char *adk_label_name(uint8_t idx)
{
    return (idx < sizeof(k_labels) / sizeof(k_labels[0])) ? k_labels[idx] : "?";
}

uint8_t adk_label_count(void)
{
    return (uint8_t)(sizeof(k_labels) / sizeof(k_labels[0]));
}

const char *adk_supply_name(uint8_t idx)
{
    return (idx < sizeof(k_supplies) / sizeof(k_supplies[0])) ? k_supplies[idx] : "?";
}

uint8_t adk_supply_count(void)
{
    return (uint8_t)(sizeof(k_supplies) / sizeof(k_supplies[0]));
}

const char *adk_result_name(adk_result_t r)
{
    switch (r) {
    case ADK_OK: return "OK";
    case ADK_ERR_NOT_DERIVED: return "NOT_DERIVED";
    case ADK_ERR_MISSING_CAPTURES: return "MISSING_CAPTURES";
    case ADK_ERR_TOO_FEW_SAMPLES: return "TOO_FEW_SAMPLES";
    case ADK_ERR_OVERLAP: return "OVERLAP";
    case ADK_ERR_GAP_TOO_SMALL: return "GAP_TOO_SMALL";
    }
    return "?";
}

const char *adk_state_label(const adk_cal_t *cal, uint8_t state)
{
    if (state == ADK_UNKNOWN) return "UNKNOWN";
    if (state >= ADK_NSTATES) return "NONE";
    if (state == ADK_RELEASED) return k_labels[0];
    return adk_label_name(cal ? cal->st[state].label : state);
}

/* ---- screen texts (lang/lang.h) ----------------------------------------- */
static const char *const k_supply_texts[] = {TXT_ADK_SUP_J14, TXT_ADK_SUP_J15, TXT_ADK_SUP_OTHER};
_Static_assert(sizeof(k_supply_texts) == sizeof(k_supplies), "one screen text per supply");

const char *adk_supply_text(uint8_t idx)
{
    return (idx < sizeof(k_supply_texts) / sizeof(k_supply_texts[0])) ? k_supply_texts[idx] : "?";
}

const char *adk_result_text(adk_result_t r)
{
    switch (r) {
    case ADK_OK: return TXT_ADK_RES_OK;
    case ADK_ERR_NOT_DERIVED: return TXT_ADK_RES_NOT_DERIVED;
    case ADK_ERR_MISSING_CAPTURES: return TXT_ADK_RES_MISSING;
    case ADK_ERR_TOO_FEW_SAMPLES: return TXT_ADK_RES_FEW_SAMPLES;
    case ADK_ERR_OVERLAP: return TXT_ADK_RES_OVERLAP;
    case ADK_ERR_GAP_TOO_SMALL: return TXT_ADK_RES_GAP;
    }
    return "?";
}

const char *adk_state_text(const adk_cal_t *cal, uint8_t state)
{
    if (state == ADK_UNKNOWN) return TXT_ADK_ST_UNKNOWN;
    if (state >= ADK_NSTATES) return TXT_ADK_ST_NONE;
    uint8_t label = (state == ADK_RELEASED) ? 0 : (cal ? cal->st[state].label : state);
    return label == 0 ? TXT_ADK_ST_RELEASED : adk_label_name(label);
}

void adk_capture_set_clear(adk_capture_set_t *cs)
{
    memset(cs, 0, sizeof(*cs));
}

bool adk_capture_add(adk_capture_set_t *cs, uint8_t state, uint16_t capture_id,
                     const stats_summary_t *s)
{
    if (state >= ADK_NSTATES || cs->n[state] >= ADK_MAX_CAPS) {
        return false;
    }
    cs->s[state][cs->n[state]] = *s;
    cs->capture_id[state][cs->n[state]] = capture_id;
    cs->n[state]++;
    return true;
}

void adk_default_params(adk_derive_params_t *p)
{
    p->min_captures = 3;
    p->min_samples = 400;
    p->min_gap_codes = 24;
    p->gap_sigma_k = 3.0f;
    p->hyst_max = 16;
    p->outer_margin_min = 16;
}

static float median_of_floats(float *v, int n)
{
    for (int i = 1; i < n; i++) {
        float x = v[i];
        int j = i - 1;
        while (j >= 0 && v[j] > x) {
            v[j + 1] = v[j];
            j--;
        }
        v[j + 1] = x;
    }
    return (n & 1) ? v[n / 2] : 0.5f * (v[n / 2 - 1] + v[n / 2]);
}

adk_result_t adk_derive(const adk_capture_set_t *cs, const adk_derive_params_t *p,
                        adk_cal_t *cal)
{
    cal->valid = 0;
    cal->bad_a = ADK_NONE;
    cal->bad_b = ADK_NONE;
    cal->n_states = ADK_NSTATES;
    memset(cal->boundary, 0, sizeof(cal->boundary));

    /* 1. pool captures per state */
    for (uint8_t s = 0; s < ADK_NSTATES; s++) {
        adk_state_cal_t *st = &cal->st[s];
        uint8_t label = st->label;
        memset(st, 0, sizeof(*st));
        st->label = (s == ADK_RELEASED) ? 0 : label;
        if (cs->n[s] == 0 || cs->n[s] < p->min_captures) {
            cal->result = ADK_ERR_MISSING_CAPTURES;
            cal->bad_a = s;
            return (adk_result_t)cal->result;
        }
        float centers[ADK_MAX_CAPS];
        double wsum = 0.0, nsum = 0.0;
        uint16_t mn = 0xFFFF, mx = 0, p01 = 0xFFFF, p99 = 0;
        for (uint8_t c = 0; c < cs->n[s]; c++) {
            const stats_summary_t *x = &cs->s[s][c];
            if (x->n < p->min_samples) {
                cal->result = ADK_ERR_TOO_FEW_SAMPLES;
                cal->bad_a = s;
                return (adk_result_t)cal->result;
            }
            centers[c] = x->median;
            wsum += (double)x->mean * x->n;
            nsum += x->n;
            if (x->min < mn) mn = x->min;
            if (x->max > mx) mx = x->max;
            if (x->p01 < p01) p01 = x->p01;
            if (x->p99 > p99) p99 = x->p99;
        }
        double gmean = wsum / nsum;
        double pooled = 0.0;
        for (uint8_t c = 0; c < cs->n[s]; c++) {
            const stats_summary_t *x = &cs->s[s][c];
            double d = (double)x->mean - gmean;
            pooled += ((double)x->std * x->std + d * d) * x->n;
        }
        st->std = (float)sqrt(pooled / nsum);
        st->center = median_of_floats(centers, cs->n[s]);
        st->obs_min = mn;
        st->obs_max = mx;
        st->obs_p01 = p01;
        st->obs_p99 = p99;
        st->n_samples = (uint32_t)nsum;
        st->n_captures = cs->n[s];
    }

    /* 2. sort states by center (stable insertion sort) */
    for (uint8_t i = 0; i < ADK_NSTATES; i++) {
        cal->order[i] = i;
    }
    for (int i = 1; i < ADK_NSTATES; i++) {
        uint8_t x = cal->order[i];
        int j = i - 1;
        while (j >= 0 && cal->st[cal->order[j]].center > cal->st[x].center) {
            cal->order[j + 1] = cal->order[j];
            j--;
        }
        cal->order[j + 1] = x;
    }

    /* 3. gaps, margins, hysteresis */
    uint16_t hyst = p->hyst_max;
    uint16_t margins[ADK_NSTATES - 1];
    for (int i = 0; i < ADK_NSTATES - 1; i++) {
        adk_state_cal_t *a = &cal->st[cal->order[i]];
        adk_state_cal_t *b = &cal->st[cal->order[i + 1]];
        if (a->obs_max >= b->obs_min) {
            cal->result = ADK_ERR_OVERLAP;
            cal->bad_a = cal->order[i];
            cal->bad_b = cal->order[i + 1];
            return (adk_result_t)cal->result;
        }
        uint16_t gap = (uint16_t)(b->obs_min - a->obs_max);
        float req = p->gap_sigma_k * (a->std + b->std);
        if (req < p->min_gap_codes) {
            req = p->min_gap_codes;
        }
        if ((float)gap < req) {
            cal->result = ADK_ERR_GAP_TOO_SMALL;
            cal->bad_a = cal->order[i];
            cal->bad_b = cal->order[i + 1];
            return (adk_result_t)cal->result;
        }
        uint16_t margin = (uint16_t)(gap / 4u);
        margins[i] = margin;
        a->acc_hi = (uint16_t)(a->obs_max + margin);
        b->acc_lo = (uint16_t)(b->obs_min - margin);
        cal->boundary[i] = (uint16_t)((a->obs_max + b->obs_min) / 2u);
        if (gap / 8u < hyst) {
            hyst = (uint16_t)(gap / 8u);
        }
    }
    /* outermost states: margin of their only neighbour pair, at least min */
    adk_state_cal_t *lo = &cal->st[cal->order[0]];
    adk_state_cal_t *hi = &cal->st[cal->order[ADK_NSTATES - 1]];
    uint16_t m_lo = margins[0] > p->outer_margin_min ? margins[0] : p->outer_margin_min;
    uint16_t m_hi = margins[ADK_NSTATES - 2] > p->outer_margin_min ? margins[ADK_NSTATES - 2]
                                                                  : p->outer_margin_min;
    lo->acc_lo = (lo->obs_min > m_lo) ? (uint16_t)(lo->obs_min - m_lo) : 0;
    hi->acc_hi = ((uint32_t)hi->obs_max + m_hi > ADK_CODE_MAX) ? ADK_CODE_MAX
                                                              : (uint16_t)(hi->obs_max + m_hi);
    cal->hyst_codes = hyst;
    cal->valid = 1;
    cal->result = ADK_OK;
    return ADK_OK;
}

uint8_t adk_classify_instant(const adk_cal_t *cal, uint16_t code, uint8_t stable)
{
    if (!cal || !cal->valid) {
        return ADK_UNKNOWN;
    }
    if (stable < ADK_NSTATES) {
        const adk_state_cal_t *s = &cal->st[stable];
        int lo = (int)s->acc_lo - cal->hyst_codes;
        int hi = (int)s->acc_hi + cal->hyst_codes;
        if ((int)code >= lo && (int)code <= hi) {
            return stable;
        }
    }
    for (uint8_t s = 0; s < ADK_NSTATES; s++) {
        if (code >= cal->st[s].acc_lo && code <= cal->st[s].acc_hi) {
            return s;
        }
    }
    return ADK_UNKNOWN;
}

void adk_classifier_init(adk_classifier_t *c, const adk_cal_t *cal)
{
    memset(c, 0, sizeof(*c));
    c->cal = cal;
    c->stable = ADK_UNKNOWN;
    c->candidate = ADK_UNKNOWN;
    c->debounce_us = cal ? (uint32_t)cal->debounce_ms * 1000u : 30000u;
    c->unknown_timeout_us = cal ? (uint32_t)cal->unknown_timeout_ms * 1000u : 250000u;
}

static int push_ev(adk_event_t *ev, int n, int max, adk_ev_type_t type, uint8_t state,
                   uint64_t t, uint32_t lat)
{
    if (n < max) {
        ev[n].type = type;
        ev[n].state = state;
        ev[n].t_us = t;
        ev[n].latency_us = lat;
        return n + 1;
    }
    return n;
}

int adk_classifier_feed(adk_classifier_t *c, uint16_t code, uint64_t t_us,
                        adk_event_t *ev, int max_ev)
{
    int n = 0;
    uint8_t inst = adk_classify_instant(c->cal, code, c->stable);
    if (inst == c->stable) {
        c->candidate = inst;
        c->candidate_since_us = t_us;
        c->depart_us = 0;
        return 0;
    }
    if (c->depart_us == 0) {
        c->depart_us = t_us ? t_us : 1;
    }
    if (inst != c->candidate) {
        c->candidate = inst;
        c->candidate_since_us = t_us;
    }
    uint64_t dur = t_us - c->candidate_since_us;
    uint32_t lat = (uint32_t)(t_us - c->depart_us);
    if (c->candidate < ADK_NSTATES && dur >= c->debounce_us) {
        if (c->stable >= 1 && c->stable < ADK_NSTATES) {
            n = push_ev(ev, n, max_ev, ADK_EV_RELEASE, c->stable, t_us, lat);
        }
        if (c->candidate >= 1) {
            n = push_ev(ev, n, max_ev, ADK_EV_PRESS, c->candidate, t_us, lat);
        }
        c->stable = c->candidate;
        c->depart_us = 0;
        c->transitions++;
    } else if (c->candidate == ADK_UNKNOWN && c->stable != ADK_UNKNOWN &&
               dur >= c->unknown_timeout_us) {
        if (c->stable >= 1 && c->stable < ADK_NSTATES) {
            n = push_ev(ev, n, max_ev, ADK_EV_RELEASE, c->stable, t_us, lat);
        }
        n = push_ev(ev, n, max_ev, ADK_EV_UNKNOWN_FAULT, ADK_UNKNOWN, t_us, lat);
        c->stable = ADK_UNKNOWN;
        c->depart_us = 0;
        c->transitions++;
    }
    return n;
}

void adk_repeat_init(adk_repeat_t *r, uint32_t delay_ms, uint32_t interval_ms)
{
    r->delay_us = delay_ms * 1000u;
    r->interval_us = interval_ms * 1000u;
    r->key = ADK_NONE;
    r->next_us = 0;
}

void adk_repeat_on_event(adk_repeat_t *r, const adk_event_t *e)
{
    if (e->type == ADK_EV_PRESS) {
        r->key = e->state;
        r->next_us = e->t_us + r->delay_us;
    } else if (e->type == ADK_EV_RELEASE || e->type == ADK_EV_UNKNOWN_FAULT) {
        r->key = ADK_NONE;
    }
}

bool adk_repeat_poll(adk_repeat_t *r, uint64_t now_us, adk_event_t *out)
{
    if (r->key == ADK_NONE || r->interval_us == 0 || now_us < r->next_us) {
        return false;
    }
    out->type = ADK_EV_REPEAT;
    out->state = r->key;
    out->t_us = now_us;
    out->latency_us = 0;
    r->next_us += r->interval_us;
    if (r->next_us <= now_us) {
        r->next_us = now_us + r->interval_us;
    }
    return true;
}

/* ---- validation --------------------------------------------------------- */
static uint32_t xorshift32(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

void adkv_start(adk_validation_t *v, uint8_t per_key, uint32_t seed,
                uint32_t prompt_timeout_ms, uint32_t released_period_ms, uint64_t now_us)
{
    memset(v, 0, sizeof(*v));
    if (per_key * ADK_NKEYS > ADKV_MAX_PROMPTS) {
        per_key = ADKV_MAX_PROMPTS / ADK_NKEYS;
    }
    v->per_key = per_key;
    v->n_prompts = (uint16_t)(per_key * ADK_NKEYS);
    for (uint16_t i = 0; i < v->n_prompts; i++) {
        v->prompts[i] = (uint8_t)(1u + (i % ADK_NKEYS));
    }
    /* Fisher-Yates shuffle so presses are independent of order */
    for (uint16_t i = v->n_prompts; i > 1; i--) {
        uint16_t j = (uint16_t)(xorshift32(&seed) % i);
        uint8_t t = v->prompts[i - 1];
        v->prompts[i - 1] = v->prompts[j];
        v->prompts[j] = t;
    }
    v->prompt_timeout_us = prompt_timeout_ms * 1000u;
    v->released_period_us = released_period_ms * 1000u;
    v->phase = (v->n_prompts > 0) ? ADKV_PROMPT : ADKV_RELEASED_PERIOD;
    v->phase_start_us = now_us;
    v->pressed_state = ADK_NONE;
}

uint8_t adkv_current_prompt(const adk_validation_t *v)
{
    if ((v->phase == ADKV_PROMPT || v->phase == ADKV_WAIT_RELEASE) && v->idx < v->n_prompts) {
        return v->prompts[v->idx];
    }
    return ADK_NONE;
}

static void adkv_next(adk_validation_t *v, uint64_t now_us)
{
    v->idx++;
    v->pressed_state = ADK_NONE;
    v->phase_start_us = now_us;
    v->phase = (v->idx >= v->n_prompts) ? ADKV_RELEASED_PERIOD : ADKV_PROMPT;
}

void adkv_on_event(adk_validation_t *v, const adk_event_t *e, uint64_t now_us)
{
    if (e->type == ADK_EV_REPEAT) {
        return; /* repeat is a separate navigation layer: never scored */
    }
    if (e->type == ADK_EV_UNKNOWN_FAULT) {
        if (v->phase != ADKV_IDLE && v->phase != ADKV_DONE) {
            v->unknown_faults++;
        }
        return;
    }
    switch (v->phase) {
    case ADKV_PROMPT: {
        if (e->type != ADK_EV_PRESS) {
            return;
        }
        uint8_t truth = v->prompts[v->idx];
        v->confusion[truth][e->state]++;
        if (e->state == truth) {
            v->recognized[truth]++;
            v->latency_sum_us[truth] += e->latency_us;
            v->latency_n[truth]++;
            if (e->latency_us > v->latency_max_us[truth]) {
                v->latency_max_us[truth] = e->latency_us;
            }
        } else {
            v->wrong[truth]++;
        }
        v->pressed_state = e->state;
        v->phase = ADKV_WAIT_RELEASE;
        break;
    }
    case ADKV_WAIT_RELEASE:
        if (e->type == ADK_EV_PRESS) {
            v->extra_events++; /* second press inside one prompt */
        } else if (e->type == ADK_EV_RELEASE) {
            adkv_next(v, now_us);
        }
        break;
    case ADKV_RELEASED_PERIOD:
        if (e->type == ADK_EV_PRESS) {
            v->extra_events++;
            v->released_extra++;
        }
        break;
    default:
        break;
    }
}

void adkv_skip(adk_validation_t *v, uint64_t now_us)
{
    if (v->phase == ADKV_PROMPT) {
        uint8_t truth = v->prompts[v->idx];
        v->missed[truth]++;
        v->confusion[truth][ADKV_COL_MISS]++;
        adkv_next(v, now_us);
    } else if (v->phase == ADKV_WAIT_RELEASE) {
        adkv_next(v, now_us);
    }
}

void adkv_tick(adk_validation_t *v, uint64_t now_us)
{
    if (v->phase == ADKV_PROMPT && v->prompt_timeout_us &&
        now_us - v->phase_start_us >= v->prompt_timeout_us) {
        adkv_skip(v, now_us);
    } else if (v->phase == ADKV_RELEASED_PERIOD &&
               now_us - v->phase_start_us >= v->released_period_us) {
        v->phase = ADKV_DONE;
    }
}

bool adkv_passed(const adk_validation_t *v)
{
    if (v->phase != ADKV_DONE || v->extra_events != 0) {
        return false;
    }
    for (uint8_t k = 1; k < ADK_NSTATES; k++) {
        if (v->wrong[k] != 0 || v->missed[k] != 0 || v->recognized[k] != v->per_key) {
            return false;
        }
    }
    return true;
}

/* ---- reports ------------------------------------------------------------ */
typedef struct {
    char *p;
    size_t cap, len;
} sbuf_t;

static void sb_printf(sbuf_t *b, const char *fmt, ...)
{
    if (b->len + 1 >= b->cap) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b->p + b->len, b->cap - b->len, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    b->len += (size_t)n;
    if (b->len >= b->cap) {
        b->len = b->cap - 1;
    }
}

uint32_t adk_cal_crc(const adk_cal_t *cal)
{
    return crc32_update(0, cal, sizeof(*cal));
}

size_t adk_cal_to_json(const adk_cal_t *cal, uint32_t integrity_crc, char *out, size_t cap)
{
    sbuf_t b = {out, cap, 0};
    if (cap) out[0] = '\0';
    sb_printf(&b, "{\n  \"schema\": \"meshboy.adkey.calibration\",\n  \"schema_version\": %u,\n",
              cal->schema);
    sb_printf(&b, "  \"build_id\": \"%s\",\n", cal->build_id);
    sb_printf(&b, "  \"valid\": %s,\n  \"result\": \"%s\",\n", cal->valid ? "true" : "false",
              adk_result_name((adk_result_t)cal->result));
    sb_printf(&b, "  \"adc\": {\"gpio\": %u, \"channel\": %u, \"resolution_bits\": %u, "
                  "\"code_min\": 0, \"code_max\": %u, \"sample_rate_hz\": %u, "
                  "\"filter\": \"running_median\", \"filter_window\": %u, "
                  "\"classifier_input\": \"filtered\"},\n",
              cal->gpio, cal->channel, cal->resolution_bits, (1u << cal->resolution_bits) - 1u,
              cal->rate_hz, cal->filter_win);
    sb_printf(&b, "  \"reference\": {\"vref_mv\": %u, \"measured\": %s, \"source\": \"%s\"},\n",
              cal->vref_mv, cal->vref_measured ? "true" : "false",
              cal->vref_measured ? "operator-measured ADC_AVDD/3V3"
                                 : "nominal ADC_AVDD=+3V3 rail via R5 0R (schematic), not measured");
    sb_printf(&b, "  \"supply\": \"%s\",\n", adk_supply_name(cal->supply_id));
    sb_printf(&b, "  \"classifier\": {\"debounce_ms\": %u, \"hysteresis_codes\": %u, "
                  "\"unknown_timeout_ms\": %u, \"settle_ms\": %u},\n",
              cal->debounce_ms, cal->hyst_codes, cal->unknown_timeout_ms, cal->settle_ms);
    sb_printf(&b, "  \"units\": {\"codes\": \"12-bit ADC code, integer\", "
                  "\"center_std\": \"ADC code, 0.1 precision\"},\n");
    sb_printf(&b, "  \"states\": [\n");
    for (uint8_t s = 0; s < ADK_NSTATES; s++) {
        const adk_state_cal_t *st = &cal->st[s];
        sb_printf(&b, "    {\"state\": %u, \"label\": \"%s\", \"captures\": %u, \"samples\": %lu, "
                      "\"center\": %.1f, \"std\": %.1f, \"obs_min\": %u, \"obs_max\": %u, "
                      "\"p01\": %u, \"p99\": %u, \"accept_lo\": %u, \"accept_hi\": %u}%s\n",
                  s, adk_state_label(cal, s), st->n_captures, (unsigned long)st->n_samples,
                  (double)st->center, (double)st->std, st->obs_min, st->obs_max, st->obs_p01,
                  st->obs_p99, st->acc_lo, st->acc_hi, (s + 1 < ADK_NSTATES) ? "," : "");
    }
    sb_printf(&b, "  ],\n  \"order_ascending\": [");
    for (uint8_t i = 0; i < ADK_NSTATES; i++) {
        sb_printf(&b, "\"%s\"%s", adk_state_label(cal, cal->order[i]),
                  (i + 1 < ADK_NSTATES) ? ", " : "");
    }
    sb_printf(&b, "],\n  \"boundaries\": [");
    for (uint8_t i = 0; i < ADK_NSTATES - 1; i++) {
        sb_printf(&b, "%u%s", cal->boundary[i], (i + 1 < ADK_NSTATES - 1) ? ", " : "");
    }
    sb_printf(&b, "],\n  \"limitations\": \"multi-button chords unsupported (reference module "
                  "reports the minimum-value key)\",\n");
    sb_printf(&b, "  \"integrity\": {\"algorithm\": \"CRC-32/IEEE over binary adk_cal_t v%u\", "
                  "\"crc32\": \"0x%08lX\"}\n}\n",
              cal->schema, (unsigned long)integrity_crc);
    return b.len;
}

size_t adk_cal_to_c(const adk_cal_t *cal, char *out, size_t cap)
{
    sbuf_t b = {out, cap, 0};
    if (cap) out[0] = '\0';
    sb_printf(&b, "/* AD KEY calibration by %s\n", cal->build_id);
    sb_printf(&b, " * GP%u/ADC%u %u-bit %u Hz median-%u\n", cal->gpio, cal->channel,
              cal->resolution_bits, cal->rate_hz, cal->filter_win);
    sb_printf(&b, " * vref %u mV (%s), valid: %s (%s)\n", cal->vref_mv,
              cal->vref_measured ? "measured" : "nominal", cal->valid ? "yes" : "NO",
              adk_result_name((adk_result_t)cal->result));
    sb_printf(&b, " * windows ascending; outside = UNKNOWN */\n");
    sb_printf(&b, "typedef struct {\n    const char *label;\n    uint16_t lo, hi;\n} adkey_window_t;\n");
    sb_printf(&b, "static const adkey_window_t ADKEY_WINDOWS[%u] = {\n", ADK_NSTATES);
    for (uint8_t i = 0; i < ADK_NSTATES; i++) {
        uint8_t s = cal->order[i];
        sb_printf(&b, "    {\"%s\", %u, %u},\n", adk_state_label(cal, s), cal->st[s].acc_lo,
                  cal->st[s].acc_hi);
    }
    sb_printf(&b, "};\n#define ADKEY_HYSTERESIS_CODES %u\n#define ADKEY_DEBOUNCE_MS %u\n",
              cal->hyst_codes, cal->debounce_ms);
    sb_printf(&b, "#define ADKEY_UNKNOWN_TIMEOUT_MS %u\n", cal->unknown_timeout_ms);
    return b.len;
}
