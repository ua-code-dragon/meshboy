/*
 * AD KEY live analyzer, guided six-state capture, classifier derivation,
 * validation (confusion matrix), interference check, repeat-after-reset
 * comparison and explicit flash save.
 *
 * Data path: timer IRQ (adc_sampler) -> ring -> adk_rt_service() in the main
 * loop: raw code -> running median (filtered) -> rolling window, capture
 * buffer, RAM log, debounced classifier -> events. No drawing or SD I/O ever
 * happens in the IRQ.
 */
#include "page_adkey.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "build_info.h"
#include "config.h"
#include "core/stats.h"
#include "core/utf8.h"
#include "hal/adc_sampler.h"
#include "hal/fs.h"
#include "hal/persist.h"
#include "lang/lang.h"
#include "sd_shared.h"
#include "pico/stdlib.h"
#include "ui.h"

#define ADK_MAGIC 0x41444B31u /* 'ADK1' */
#define NCH 2
#define RING 512u
#define CHART_X 4
#define CHART_Y 196
#define CHART_W 400
#define CHART_H 84

/* ---------------------------------------------------------------- runtime */
static uint8_t s_ch;                       /* active channel */
static adk_cal_t s_cal[NCH];
static persist_status_t s_boot_ps[NCH];
static bool s_saved[NCH];                  /* active cal equals flash content */
static median_filter_t s_mf;
static adk_classifier_t s_cls;
static uint32_t s_key_presses[ADK_NSTATES];
static adk_repeat_t s_rep;
static adk_counts_t s_counts;
static uint16_t s_ring_raw[RING], s_ring_filt[RING];
static uint32_t s_ring_head, s_ring_count;
static uint16_t s_last_raw, s_last_filt;
static char s_last_event[64] = "-"; /* screen text, UTF-8 */

static adk_log_t s_log[CFG_ADK_LOG_ENTRIES];
static uint32_t s_log_n, s_log_dropped;
static bool s_log_live;

static adk_capture_set_t s_caps, s_cmp_caps;
static uint8_t s_labels[ADK_NSTATES] = {0, 1, 2, 3, 4, 5};
static uint8_t s_supply;
static uint16_t s_vref_mv = CFG_ADC_VREF_NOMINAL_MV;
static bool s_vref_measured;
static uint8_t s_caps_per_state = CFG_ADK_CAPTURES_PER_STATE;
static uint16_t s_debounce_ms = CFG_ADK_DEBOUNCE_MS;

typedef enum { CAP_IDLE, CAP_PROMPT, CAP_SETTLE, CAP_RUN, CAP_REVIEW } cap_phase_t;
static struct {
    cap_phase_t phase;
    bool compare;
    uint8_t state, idx;
    uint64_t settle_end;
    uint16_t buf[CFG_ADK_CAPTURE_SAMPLES];
    uint16_t scratch[CFG_ADK_CAPTURE_SAMPLES];
    uint16_t n;
    stats_summary_t st;
    uint16_t id_counter;
} s_cap;

static adk_validation_t s_val;
static bool s_val_active;

/* interference */
typedef enum { IF_IDLE, IF_BASE, IF_LOAD, IF_DONE } if_phase_t;
static struct {
    if_phase_t phase;
    uint64_t end;
    uint16_t mn[2], mx[2];
    double sum[2], sum2[2];
    uint32_t n[2];
    uint32_t events[2];
    bool sd;
    sdc_job_t job;
    uint32_t sd_cycles, sd_fail;
    uint32_t frames;
} s_if;
static uint8_t s_if_buf[1024], s_if_exp[1024];
static char s_if_summary[128] = "not run"; /* English, for the report */
static char s_if_text[192] = TXT_ADK_IF_NOT_RUN; /* the same for the screen, UTF-8 */

static void cal_meta(adk_cal_t *c)
{
    c->schema = ADK_CAL_SCHEMA;
    c->gpio = (s_ch == 0) ? PIN_ADKEY1 : PIN_ADKEY2;
    c->channel = s_ch;
    c->resolution_bits = 12;
    c->filter_win = CFG_ADK_FILTER_WIN;
    c->rate_hz = CFG_ADK_RATE_HZ;
    c->debounce_ms = s_debounce_ms;
    c->unknown_timeout_ms = CFG_ADK_UNKNOWN_TIMEOUT_MS;
    c->settle_ms = CFG_ADK_SETTLE_MS;
    c->vref_mv = s_vref_mv;
    c->vref_measured = s_vref_measured;
    c->supply_id = s_supply;
    for (int s = 1; s < ADK_NSTATES; s++) c->st[s].label = s_labels[s];
    snprintf(c->build_id, sizeof(c->build_id), "%s", BUILD_ID);
}

static void classifier_reset(void)
{
    adk_classifier_init(&s_cls, &s_cal[s_ch]);
    adk_repeat_init(&s_rep, CFG_ADK_REPEAT_DELAY_MS, CFG_ADK_REPEAT_MS);
    median_filter_init(&s_mf, CFG_ADK_FILTER_WIN);
}

void adk_rt_init(void)
{
    for (int ch = 0; ch < NCH; ch++) {
        memset(&s_cal[ch], 0, sizeof(s_cal[ch]));
        s_boot_ps[ch] = persist_load((persist_slot_t)(PERSIST_SLOT_ADKEY0 + ch), ADK_MAGIC,
                                     ADK_CAL_SCHEMA, &s_cal[ch], sizeof(s_cal[ch]), NULL);
        if (s_boot_ps[ch] != PERSIST_OK) {
            memset(&s_cal[ch], 0, sizeof(s_cal[ch]));
            s_cal[ch].result = ADK_ERR_NOT_DERIVED;
        } else {
            s_saved[ch] = true;
        }
    }
    const adk_cal_t *c = &s_cal[0];
    if (s_boot_ps[0] == PERSIST_OK) {
        for (int s = 1; s < ADK_NSTATES; s++) s_labels[s] = c->st[s].label;
        s_supply = c->supply_id;
        s_vref_mv = c->vref_mv;
        s_vref_measured = c->vref_measured;
        s_debounce_ms = c->debounce_ms;
    }
    classifier_reset();
    adcs_init();
    adcs_start(CFG_ADK_RATE_HZ);
}

const char *adk_rt_cal_state_name(void)
{
    static char buf[64];
    const adk_cal_t *c = &s_cal[s_ch];
    if (c->valid) {
        snprintf(buf, sizeof(buf), "ADC%u VALID (%s)", s_ch, s_saved[s_ch] ? "saved" : "NOT saved");
    } else if (c->result != ADK_ERR_NOT_DERIVED) {
        snprintf(buf, sizeof(buf), "ADC%u INVALID: %s", s_ch,
                 adk_result_name((adk_result_t)c->result));
    } else if (s_boot_ps[s_ch] == PERSIST_EMPTY || s_boot_ps[s_ch] == PERSIST_OK) {
        snprintf(buf, sizeof(buf), "ADC%u NOT CALIBRATED", s_ch);
    } else {
        snprintf(buf, sizeof(buf), "ADC%u saved cal %s -> NOT CALIBRATED", s_ch,
                 persist_status_name(s_boot_ps[s_ch]));
    }
    return buf;
}

/* persist_status_name() for the screen */
static const char *persist_text(persist_status_t s)
{
    switch (s) {
    case PERSIST_OK: return TXT_ADK_PS_OK;
    case PERSIST_EMPTY: return TXT_ADK_PS_EMPTY;
    case PERSIST_CORRUPT: return TXT_ADK_PS_CORRUPT;
    case PERSIST_WRONG_VERSION: return TXT_ADK_PS_VERSION;
    case PERSIST_WRITE_FAILED: return TXT_ADK_PS_WRITE;
    case PERSIST_VERIFY_FAILED: return TXT_ADK_PS_VERIFY;
    }
    return "?";
}

/* adk_rt_cal_state_name() for the screen; the live page has 23 columns for it */
const char *adk_rt_cal_state_text(void)
{
    static char buf[96]; /* UTF-8: 2 bytes a Cyrillic letter */
    const adk_cal_t *c = &s_cal[s_ch];
    if (c->valid) {
        snprintf(buf, sizeof(buf), TXT_ADK_CAL_VALID, s_ch,
                 s_saved[s_ch] ? TXT_ADK_CAL_SAVED : TXT_ADK_CAL_NOT_SAVED);
    } else if (c->result != ADK_ERR_NOT_DERIVED) {
        snprintf(buf, sizeof(buf), TXT_ADK_CAL_INVALID, s_ch,
                 adk_result_text((adk_result_t)c->result));
    } else if (s_boot_ps[s_ch] == PERSIST_EMPTY || s_boot_ps[s_ch] == PERSIST_OK) {
        snprintf(buf, sizeof(buf), TXT_ADK_CAL_NONE, s_ch);
    } else {
        snprintf(buf, sizeof(buf), TXT_ADK_CAL_LOST, s_ch, persist_text(s_boot_ps[s_ch]));
    }
    return buf;
}

int adk_rt_erase_saved(void)
{
    int rc = (int)persist_erase((persist_slot_t)(PERSIST_SLOT_ADKEY0 + s_ch));
    s_saved[s_ch] = false;
    s_boot_ps[s_ch] = PERSIST_EMPTY;
    return rc;
}

uint8_t adk_rt_channel(void) { return s_ch; }
const adk_cal_t *adk_rt_cal(void) { return &s_cal[s_ch]; }
const adk_capture_set_t *adk_rt_captures(void) { return &s_caps; }
const adk_capture_set_t *adk_rt_compare_captures(void) { return &s_cmp_caps; }
const adk_validation_t *adk_rt_validation(void) { return &s_val; }
const adk_counts_t *adk_rt_counts(void) { return &s_counts; }
uint32_t adk_rt_log_count(void) { return s_log_n; }
uint32_t adk_rt_log_dropped(void) { return s_log_dropped; }
const adk_log_t *adk_rt_log_get(uint32_t i) { return i < s_log_n ? &s_log[i] : NULL; }
const char *adk_rt_interference_summary(void) { return s_if_summary; }
uint16_t adk_rt_last_filtered(void) { return s_last_filt; }

static void log_sample(uint64_t t, uint16_t raw, uint16_t filt, uint8_t prompted, uint8_t cap)
{
    if (s_log_n >= CFG_ADK_LOG_ENTRIES) {
        s_log_dropped++;
        return;
    }
    adk_log_t *e = &s_log[s_log_n++];
    e->t_us = (uint32_t)t;
    e->raw = raw;
    e->filt = filt;
    e->ch = s_ch;
    e->prompted = prompted;
    e->predicted = s_cal[s_ch].valid ? s_cls.stable : ADK_NONE;
    e->capture = cap;
}

static void on_event(const adk_event_t *e)
{
    switch (e->type) {
    case ADK_EV_PRESS:
        s_counts.presses++;
        if (e->state < ADK_NSTATES) s_key_presses[e->state]++;
        snprintf(s_last_event, sizeof(s_last_event), TXT_ADK_EV_PRESS,
                 adk_state_text(&s_cal[s_ch], e->state), (unsigned long)(e->latency_us / 1000u));
        break;
    case ADK_EV_RELEASE:
        s_counts.releases++;
        snprintf(s_last_event, sizeof(s_last_event), TXT_ADK_EV_RELEASE,
                 adk_state_text(&s_cal[s_ch], e->state));
        break;
    case ADK_EV_REPEAT:
        s_counts.repeats++;
        break;
    case ADK_EV_UNKNOWN_FAULT:
        s_counts.unknown_faults++;
        snprintf(s_last_event, sizeof(s_last_event), TXT_ADK_EV_UNKNOWN, CFG_ADK_UNKNOWN_TIMEOUT_MS);
        break;
    }
    if (e->type != ADK_EV_REPEAT) {
        adk_repeat_on_event(&s_rep, e);
    }
    if (s_val_active) {
        adkv_on_event(&s_val, e, e->t_us);
    }
    if (s_if.phase == IF_BASE || s_if.phase == IF_LOAD) {
        if (e->type != ADK_EV_REPEAT) s_if.events[s_if.phase == IF_LOAD]++;
    }
}

bool adk_rt_ready(void)
{
    return s_cal[s_ch].valid != 0;
}

uint8_t adk_rt_held(void)
{
    uint8_t st = s_cls.stable;
    return (adk_rt_ready() && st >= 1 && st <= ADK_NKEYS) ? st : 0;
}

uint32_t adk_rt_key_presses(uint8_t key)
{
    return key < ADK_NSTATES ? s_key_presses[key] : 0;
}

void adk_rt_service(uint64_t now_us)
{
    adc_sample_t smp;
    int budget = 256;
    while (budget-- > 0 && adcs_pop(&smp)) {
        uint16_t raw = smp.raw[s_ch];
        uint16_t filt = median_filter_push(&s_mf, raw);
        s_last_raw = raw;
        s_last_filt = filt;
        s_ring_raw[s_ring_head] = raw;
        s_ring_filt[s_ring_head] = filt;
        s_ring_head = (s_ring_head + 1u) % RING;
        if (s_ring_count < RING) s_ring_count++;

        if (s_cap.phase == CAP_SETTLE && smp.t_us >= s_cap.settle_end) {
            s_cap.phase = CAP_RUN;
            s_cap.n = 0;
        }
        if (s_cap.phase == CAP_RUN) {
            s_cap.buf[s_cap.n++] = raw;
            log_sample(smp.t_us, raw, filt, s_cap.state, (uint8_t)s_cap.id_counter);
            if (s_cap.n >= CFG_ADK_CAPTURE_SAMPLES) {
                stats_compute_u16(s_cap.buf, s_cap.n, s_cap.scratch, CFG_ADK_CLIP_LO,
                                  CFG_ADK_CLIP_HI, &s_cap.st);
                s_cap.phase = CAP_REVIEW;
            }
        } else if (s_val_active) {
            uint8_t pr = adkv_current_prompt(&s_val);
            log_sample(smp.t_us, raw, filt,
                       s_val.phase == ADKV_RELEASED_PERIOD ? ADK_RELEASED : pr, 0xFF);
        } else if (s_log_live) {
            log_sample(smp.t_us, raw, filt, ADK_NONE, 0xFF);
        }
        if (s_if.phase == IF_BASE || s_if.phase == IF_LOAD) {
            int k = (s_if.phase == IF_LOAD);
            if (raw < s_if.mn[k]) s_if.mn[k] = raw;
            if (raw > s_if.mx[k]) s_if.mx[k] = raw;
            s_if.sum[k] += raw;
            s_if.sum2[k] += (double)raw * raw;
            s_if.n[k]++;
        }
        if (s_cal[s_ch].valid) {
            adk_event_t ev[2];
            int n = adk_classifier_feed(&s_cls, filt, smp.t_us, ev, 2);
            for (int i = 0; i < n; i++) on_event(&ev[i]);
        }
    }
    adk_event_t rep;
    if (adk_repeat_poll(&s_rep, now_us, &rep)) {
        on_event(&rep);
    }
    if (s_val_active) {
        adkv_tick(&s_val, now_us);
    }
}

/* ================================================================== UI */
typedef enum { V_LIVE, V_SETUP, V_CAPTURE, V_DERIVED, V_CCODE, V_VALIDATE, V_VRESULT, V_MORE,
               V_INTERF, V_CMP_RESULT } view_t;
static view_t s_view;
static uint64_t s_next_draw;
static int s_last_val_idx = -1, s_last_val_phase = -1;

enum { B_CAL = 1, B_VAL, B_SETUP, B_MORE, B_START, B_ACCEPT, B_RETRY, B_ABORT, B_SAVE, B_CCODE,
       B_REDO, B_DONE, B_SKIP, B_INTERF, B_COMPARE, B_ERASE, B_CLRLOG, B_LOGLIVE, B_CHSW,
       B_SUPPLY, B_VMINUS, B_VPLUS, B_VMEAS, B_CMINUS, B_CPLUS, B_DBMINUS, B_DBPLUS,
       B_LABEL0 = 100 };

static const ui_btn_t k_live_btns[] = {
    {{4, 284, 116, 34}, TXT_ADK_BTN_CALIBRATE, B_CAL},
    {{124, 284, 116, 34}, TXT_ADK_BTN_VALIDATE, B_VAL},
    {{244, 284, 116, 34}, TXT_ADK_BTN_SETUP, B_SETUP},
    {{364, 284, 112, 34}, TXT_ADK_BTN_MORE, B_MORE},
};
static const ui_btn_t k_prompt_btns[] = {
    {{60, 230, 170, 60}, TXT_ADK_BTN_START, B_START},
    {{250, 230, 170, 60}, TXT_ADK_BTN_ABORT, B_ABORT},
};
static const ui_btn_t k_review_btns[] = {
    {{10, 260, 150, 50}, TXT_ADK_BTN_ACCEPT, B_ACCEPT},
    {{165, 260, 150, 50}, TXT_ADK_BTN_RETRY, B_RETRY},
    {{320, 260, 150, 50}, TXT_ADK_BTN_ABORT, B_ABORT},
};
static const ui_btn_t k_derived_btns[] = {
    {{4, 284, 116, 34}, TXT_ADK_BTN_SAVE, B_SAVE},
    {{124, 284, 116, 34}, TXT_ADK_BTN_CCODE, B_CCODE},
    {{244, 284, 116, 34}, TXT_ADK_BTN_REDO, B_REDO},
    {{364, 284, 112, 34}, TXT_ADK_BTN_DONE, B_DONE},
};
static const ui_btn_t k_done_btn[] = {{{364, 284, 112, 34}, TXT_ADK_BTN_DONE, B_DONE}};
static const ui_btn_t k_val_btns[] = {
    {{60, 262, 170, 50}, TXT_ADK_BTN_SKIP, B_SKIP},
    {{250, 262, 170, 50}, TXT_ADK_BTN_ABORT, B_ABORT},
};
static const ui_btn_t k_more_btns[] = {
    {{10, 40, 225, 46}, TXT_ADK_BTN_INTERF, B_INTERF},
    {{245, 40, 225, 46}, TXT_ADK_BTN_COMPARE, B_COMPARE},
    {{10, 94, 225, 46}, TXT_ADK_BTN_ERASE, B_ERASE},
    {{245, 94, 225, 46}, TXT_ADK_BTN_CLRLOG, B_CLRLOG},
    {{10, 148, 225, 46}, TXT_ADK_BTN_LOGLIVE, B_LOGLIVE},
    {{245, 148, 225, 46}, TXT_ADK_BTN_CHANNEL, B_CHSW},
};
static ui_btn_t s_setup_btns[16];
static int s_nsetup;

static void header(const char *what)
{
    char t[96]; /* UTF-8: 2 bytes a Cyrillic letter */
    snprintf(t, sizeof(t), TXT_ADK_HEADER, s_ch ? PIN_ADKEY2 : PIN_ADKEY1, s_ch, what);
    ui_header(t, true);
}

static uint16_t state_color(uint8_t s)
{
    static const uint16_t cols[ADK_NSTATES] = {
        RGB565(0x20, 0x40, 0x20), RGB565(0x40, 0x18, 0x18), RGB565(0x40, 0x30, 0x08),
        RGB565(0x10, 0x28, 0x48), RGB565(0x38, 0x10, 0x40), RGB565(0x08, 0x38, 0x38)};
    return s < ADK_NSTATES ? cols[s] : C_BG;
}

static void draw_chart(void)
{
    static uint8_t col[CHART_H * 3];
    const adk_cal_t *c = &s_cal[s_ch];
    /* background per row: acceptance window colour, guard bands black */
    static uint16_t rowbg[CHART_H];
    for (int y = 0; y < CHART_H; y++) {
        uint16_t code_hi = (uint16_t)(4095 - (y * 4096) / CHART_H);
        uint16_t code_lo = (uint16_t)(4095 - ((y + 1) * 4096 - 1) / CHART_H);
        rowbg[y] = C_BG;
        if (c->valid) {
            for (uint8_t s = 0; s < ADK_NSTATES; s++) {
                if (code_hi >= c->st[s].acc_lo && code_lo <= c->st[s].acc_hi) {
                    rowbg[y] = state_color(s);
                }
            }
        }
    }
    uint32_t n = s_ring_count < CHART_W ? s_ring_count : CHART_W;
    for (int x = 0; x < CHART_W; x++) {
        int yv = -1;
        int k = CHART_W - 1 - x; /* samples back from newest */
        if ((uint32_t)k < n) {
            uint16_t v = s_ring_filt[(s_ring_head + RING - 1u - (uint32_t)k) % RING];
            yv = CHART_H - 1 - (v * CHART_H) / 4096;
        }
        for (int y = 0; y < CHART_H; y++) {
            uint16_t cc = (y == yv || y == yv - 1) ? C_FG : rowbg[y];
            lcd_565_to_rgb(cc, &col[y * 3]);
        }
        lcd_begin_window(CHART_X + x, CHART_Y, 1, CHART_H);
        lcd_push_bytes(col, sizeof(col));
        lcd_end();
    }
}

static void draw_live_static(void)
{
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_LIVE);
    gfx_rect(CHART_X - 1, CHART_Y - 1, CHART_W + 2, CHART_H + 2, C_DIM);
    gfx_text(410, CHART_Y, "4095", C_DIM, C_BG, 1, 0);
    gfx_text(410, CHART_Y + CHART_H - 16, "0", C_DIM, C_BG, 1, 0);
    gfx_text(410, CHART_Y + 30, TXT_ADK_CHART_2S, C_DIM, C_BG, 1, 0);
    ui_draw_btns(k_live_btns, 4);
}

static void draw_live_values(void)
{
    stats_summary_t rs;
    stats_ring_u16(s_ring_raw, RING, s_ring_head, s_ring_count, CFG_ADK_RATE_HZ, &rs);
    adcs_stats_t as;
    adcs_get_stats(&as);
    const adk_cal_t *c = &s_cal[s_ch];
    float v_est = s_last_filt * (float)s_vref_mv / 4096.0f;
    gfx_textf(4, 34, C_FG, C_BG, 1, 472, TXT_ADK_LIVE_RAW,
              s_last_raw, s_last_filt, (double)(v_est / 1000.0f), s_vref_mv,
              s_vref_measured ? TXT_ADK_VREF_MEAS : TXT_ADK_VREF_NOM);
    gfx_textf(4, 52, C_FG, C_BG, 1, 472, TXT_ADK_LIVE_STATS,
              rs.min, rs.max, (double)rs.mean, (double)rs.std, (unsigned long)rs.n);
    const char *key = c->valid ? adk_state_text(c, s_cls.stable) : TXT_ADK_NOT_CAL;
    uint16_t kc = !c->valid ? C_GRAY : s_cls.stable == ADK_UNKNOWN ? C_RED
                  : s_cls.stable == ADK_RELEASED ? C_FG : C_ACCENT;
    /* key up to 17 letters at scale 2 (272 px); the state column right of it
     * has 23 columns */
    gfx_textf(4, 72, kc, C_BG, 2, 276, "%s", key);
    gfx_textf(286, 72, C_DIM, C_BG, 1, 190, "%s", adk_rt_cal_state_text());
    gfx_textf(286, 90, C_DIM, C_BG, 1, 190, TXT_ADK_LIVE_HYST, c->hyst_codes, s_debounce_ms);
    gfx_textf(4, 108, C_FG, C_BG, 1, 472, TXT_ADK_LIVE_EVENTS,
              (unsigned long)s_counts.presses, (unsigned long)s_counts.releases,
              (unsigned long)s_counts.repeats, (unsigned long)s_counts.unknown_faults,
              s_last_event);
    gfx_textf(4, 126, C_DIM, C_BG, 1, 472,
              TXT_ADK_LIVE_ADC,
              (unsigned long)as.rate_hz, CFG_ADK_FILTER_WIN, (unsigned long)as.total,
              (unsigned long)as.late, (unsigned long)as.missed_periods, (unsigned long)as.dropped);
    char warn[192] = ""; /* all five warnings and spaces, UTF-8 (about 120 bytes) */
    const char *w[5] = {NULL};
    int nw = 0;
    if (rs.min <= CFG_ADK_CLIP_LO || rs.max >= CFG_ADK_CLIP_HI) w[nw++] = TXT_ADK_W_CLIP;
    if (rs.std > CFG_ADK_NOISE_WARN_STD) w[nw++] = TXT_ADK_W_NOISY;
    if (!c->valid && c->result != ADK_ERR_NOT_DERIVED) w[nw++] = TXT_ADK_W_CAL;
    if (as.dropped || as.missed_periods) w[nw++] = TXT_ADK_W_MISSED;
    if (s_log_n >= CFG_ADK_LOG_ENTRIES) w[nw++] = TXT_ADK_W_LOG_FULL;
    for (int i = 0; i < nw; i++) {
        strcat(warn, w[i]);
        strcat(warn, " ");
    }
    gfx_textf(4, 144, warn[0] ? C_RED : C_DIM, C_BG, 1, 472, "%s",
              warn[0] ? warn : TXT_ADK_LIVE_NO_WARN);
    gfx_textf(4, 162, C_DIM, C_BG, 1, 472, TXT_ADK_LIVE_LOG, (unsigned long)s_log_n,
              CFG_ADK_LOG_ENTRIES, s_log_live ? TXT_ADK_LIVE_REC : "", (unsigned long)s_log_dropped);
    draw_chart();
}

/* --------------------------------------------------------------- capture */
static const char *slabel(uint8_t s)
{
    return s == ADK_RELEASED ? TXT_ADK_ST_RELEASED : adk_label_name(s_labels[s]);
}

/* State name for the 8-column label column of the tables (%-8s counts bytes,
 * a Cyrillic letter takes 2). */
static const char *col_label(char *out, size_t cap, const adk_cal_t *c, uint8_t s)
{
    const char *t = adk_state_text(c, s);
    if (strcmp(t, TXT_ADK_ST_RELEASED) == 0) t = TXT_ADK_ST_RELEASED_COL;
    return utf8_pad(out, cap, t, 8);
}

/* s on two lines of cols letters (pad_w px each) from (x, y), broken at the
 * last space that fits; whatever does not fit the second line is clipped. */
static void text_2lines(int x, int y, const char *s, uint16_t color, int cols, int pad_w)
{
    char l1[192];
    size_t len = strlen(s), i = 0, brk = 0;
    int n = 0;
    while (i < len && n < cols) { /* i: first byte after cols letters */
        if (s[i] == ' ') brk = i;
        i++;
        while (i < len && ((uint8_t)s[i] & 0xC0u) == 0x80u) i++;
        n++;
    }
    const char *rest = "";
    if (i < len) {
        if (s[i] == ' ' || brk == 0) brk = i;
        rest = s + brk + (s[brk] == ' ');
        i = brk;
    }
    if (i >= sizeof(l1)) i = sizeof(l1) - 1;
    memcpy(l1, s, i);
    l1[i] = '\0';
    utf8_trim_partial(l1);
    gfx_text(x, y, l1, color, C_BG, 1, pad_w);
    gfx_text(x, y + 18, rest, color, C_BG, 1, pad_w);
}

static void cap_draw_prompt(void)
{
    lcd_fill_screen(C_BG);
    header(s_cap.compare ? TXT_ADK_H_COMPARE : TXT_ADK_H_CAPTURE);
    int total = s_cap.compare ? 1 : s_caps_per_state;
    gfx_textf(10, 40, C_FG, C_BG, 1, 0, TXT_ADK_CAP_STATE, s_cap.state + 1,
              s_cap.idx + 1, total);
    gfx_textf(10, 64, C_ACCENT, C_BG, 3, 0, "%s", slabel(s_cap.state));
    if (s_cap.state == ADK_RELEASED) {
        gfx_text(10, 124, TXT_ADK_CAP_HANDS_OFF, C_FG, C_BG, 1, 0);
    } else {
        gfx_textf(10, 124, C_FG, C_BG, 1, 0, TXT_ADK_CAP_HOLD,
                  s_cap.state, slabel(s_cap.state));
        gfx_text(10, 142, TXT_ADK_CAP_THEN, C_FG, C_BG, 1, 0);
        gfx_text(10, 160, TXT_ADK_CAP_RELEASE, C_DIM, C_BG, 1, 0);
    }
    gfx_textf(10, 190, C_DIM, C_BG, 1, 0, TXT_ADK_CAP_SETTLE,
              CFG_ADK_SETTLE_MS, CFG_ADK_CAPTURE_SAMPLES, CFG_ADK_RATE_HZ);
    ui_draw_btns(k_prompt_btns, 2);
}

static void cap_draw_review(void)
{
    stats_summary_t *s = &s_cap.st;
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_REVIEW);
    gfx_textf(10, 36, C_ACCENT, C_BG, 2, 0, "%s  #%u", slabel(s_cap.state), s_cap.idx + 1);
    gfx_textf(10, 76, C_FG, C_BG, 1, 0, TXT_ADK_REV_SAMPLES, (unsigned long)s->n,
              (unsigned long)s->clip);
    gfx_textf(10, 96, C_FG, C_BG, 1, 0, TXT_ADK_REV_MINMAX, s->min, s->max,
              s->max - s->min);
    gfx_textf(10, 116, C_FG, C_BG, 1, 0, TXT_ADK_REV_MEAN, (double)s->mean,
              (double)s->median, (double)s->std);
    gfx_textf(10, 136, C_FG, C_BG, 1, 0, TXT_ADK_REV_PCT, s->p01, s->p99);
    int y = 164;
    if (s->std > CFG_ADK_NOISE_WARN_STD) {
        gfx_text(10, y, TXT_ADK_REV_NOISY, C_RED, C_BG, 1, 0);
        y += 18;
    }
    if (s->clip) {
        gfx_text(10, y, TXT_ADK_REV_RAIL, C_ACCENT, C_BG, 1, 0);
        y += 18;
    }
    if (s_cap.compare && s_cal[s_ch].valid) {
        const adk_state_cal_t *sc = &s_cal[s_ch].st[s_cap.state];
        gfx_textf(10, y, C_DIM, C_BG, 1, 0, TXT_ADK_REV_SAVED,
                  (double)sc->center, (double)sc->std, sc->acc_lo, sc->acc_hi);
    }
    ui_draw_btns(k_review_btns, 3);
}

static void cap_start(bool compare)
{
    s_cap.compare = compare;
    s_cap.state = 0;
    s_cap.idx = 0;
    s_cap.phase = CAP_PROMPT;
    if (compare) {
        adk_capture_set_clear(&s_cmp_caps);
        results_set(T_ADKEY_REPEAT, TS_RUNNING, app_uptime_ms(), "%s", TXT_ADK_CAPTURING);
    } else {
        adk_capture_set_clear(&s_caps);
        results_set(T_ADKEY_CAL, TS_RUNNING, app_uptime_ms(), "%s", TXT_ADK_CAPTURING);
    }
    s_view = V_CAPTURE;
    cap_draw_prompt();
}

static void draw_derived(void);
static void draw_cmp_result(void);

static void derive_now(void)
{
    adk_cal_t *c = &s_cal[s_ch];
    memset(c, 0, sizeof(*c));
    cal_meta(c);
    adk_derive_params_t p;
    adk_default_params(&p);
    p.min_captures = s_caps_per_state;
    p.min_samples = CFG_ADK_CAPTURE_SAMPLES;
    p.min_gap_codes = CFG_ADK_MIN_GAP_CODES;
    p.gap_sigma_k = CFG_ADK_GAP_SIGMA_K;
    p.hyst_max = CFG_ADK_HYST_CODES;
    adk_result_t r = adk_derive(&s_caps, &p, c);
    s_saved[s_ch] = false;
    classifier_reset();
    if (r == ADK_OK) {
        results_set(T_ADKEY_CAL, TS_PASS, app_uptime_ms(), TXT_ADK_R_DERIVED, s_caps_per_state);
    } else {
        results_set(T_ADKEY_CAL, TS_FAIL, app_uptime_ms(), "%s (%s/%s)", adk_result_text(r),
                    adk_state_text(c, c->bad_a), adk_state_text(c, c->bad_b));
    }
    results_detail(T_ADKEY_CAL, TXT_ADK_R_CAL_DETAIL,
                   c->gpio, c->channel, c->hyst_codes, c->debounce_ms, c->vref_mv,
                   c->vref_measured ? TXT_ADK_MEASURED : TXT_ADK_NOMINAL, c->supply_id);
    s_view = V_DERIVED;
    draw_derived();
}

static void cap_accept(void)
{
    adk_capture_set_t *set = s_cap.compare ? &s_cmp_caps : &s_caps;
    adk_capture_add(set, s_cap.state, s_cap.id_counter, &s_cap.st);
    s_cap.id_counter++;
    int per = s_cap.compare ? 1 : s_caps_per_state;
    if (++s_cap.idx >= per) {
        s_cap.idx = 0;
        if (++s_cap.state >= ADK_NSTATES) {
            s_cap.phase = CAP_IDLE;
            if (s_cap.compare) {
                s_view = V_CMP_RESULT;
                draw_cmp_result();
            } else {
                derive_now();
            }
            return;
        }
    }
    s_cap.phase = CAP_PROMPT;
    cap_draw_prompt();
}

/* -------------------------------------------------------------- derived */
static void draw_derived(void)
{
    const adk_cal_t *c = &s_cal[s_ch];
    const char *res = adk_result_text((adk_result_t)c->result);
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_CLASSIFIER);
    if (c->valid) {
        gfx_textf(6, 34, C_GREEN, C_BG, 1, 468, TXT_ADK_DER_VALID, res);
    } else if (c->bad_b != ADK_NONE) {
        gfx_textf(6, 34, C_RED, C_BG, 1, 468, TXT_ADK_DER_INVALID2, res,
                  adk_state_text(c, c->bad_a), adk_state_text(c, c->bad_b));
    } else {
        gfx_textf(6, 34, C_RED, C_BG, 1, 468, TXT_ADK_DER_INVALID1, res,
                  adk_state_text(c, c->bad_a));
    }
    gfx_text(6, 54, TXT_ADK_DER_HEAD, C_ACCENT, C_BG, 1, 468);
    for (int i = 0; i < ADK_NSTATES; i++) {
        uint8_t s = c->valid ? c->order[i] : (uint8_t)i;
        const adk_state_cal_t *st = &c->st[s];
        char lb[32];
        gfx_textf(6, 72 + i * 18, C_FG, C_BG, 1, 468, "%s %7.1f %5.1f %5u-%-5u %5u-%-5u",
                  col_label(lb, sizeof(lb), c, s), (double)st->center, (double)st->std,
                  st->obs_min, st->obs_max, st->acc_lo, st->acc_hi);
    }
    if (c->valid) {
        gfx_textf(6, 186, C_FG, C_BG, 1, 468, TXT_ADK_DER_BOUNDS, c->boundary[0],
                  c->boundary[1], c->boundary[2], c->boundary[3], c->boundary[4]);
        gfx_textf(6, 204, C_FG, C_BG, 1, 468, TXT_ADK_DER_PARAMS, c->hyst_codes,
                  c->debounce_ms, c->unknown_timeout_ms);
        gfx_text(6, 222, TXT_ADK_DER_GAPS, C_DIM, C_BG, 1, 468);
        gfx_text(6, 240, TXT_ADK_DER_CHORDS, C_DIM, C_BG, 1, 468);
    } else {
        gfx_text(6, 204, TXT_ADK_DER_NOT_FORCED, C_ACCENT, C_BG, 1, 468);
        gfx_text(6, 222, TXT_ADK_DER_WIRING, C_ACCENT, C_BG, 1, 468);
    }
    gfx_textf(6, 260, s_saved[s_ch] ? C_GREEN : C_DIM, C_BG, 1, 468, "%s",
              s_saved[s_ch] ? TXT_ADK_DER_SAVED : TXT_ADK_DER_NOT_SAVED);
    ui_draw_btns(k_derived_btns, 4);
}

static int s_ccode_off;
static void draw_ccode(void)
{
    static char txt[1536];
    adk_cal_to_c(&s_cal[s_ch], txt, sizeof(txt));
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_CCODE);
    int y = 34, line = 0;
    char *p = txt;
    gfx_audit_data(true); /* the code itself is C: it stays as it is in every language */
    while (*p && y < 280) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = '\0';
        if (line++ >= s_ccode_off) {
            gfx_text(2, y, p, C_FG, C_BG, 1, 476);
            y += 16;
        }
        if (!nl) break;
        p = nl + 1;
    }
    gfx_audit_data(false);
    if (!*p || y < 280) s_ccode_off = -12; /* next tap wraps to the top */
    gfx_text(4, 296, TXT_ADK_CCODE_HINT, C_DIM, C_BG, 1, 352);
    ui_draw_btns(k_done_btn, 1);
}

/* ------------------------------------------------------------ validation */
static void val_draw(void)
{
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_VALIDATION);
    ui_draw_btns(k_val_btns, 2);
}

static void val_update(uint64_t now)
{
    adk_validation_t *v = &s_val;
    if (v->phase == ADKV_PROMPT || v->phase == ADKV_WAIT_RELEASE) {
        uint8_t k = adkv_current_prompt(v);
        gfx_textf(10, 40, C_FG, C_BG, 1, 460, TXT_ADK_VAL_PROMPT,
                  v->idx + 1, v->n_prompts, v->per_key);
        gfx_textf(10, 70, v->phase == ADKV_PROMPT ? C_ACCENT : C_DIM, C_BG, 3, 460, "%s %s",
                  v->phase == ADKV_PROMPT ? TXT_ADK_VAL_PRESS : TXT_ADK_VAL_RELEASE,
                  adk_state_text(&s_cal[s_ch], k));
        uint32_t left = v->prompt_timeout_us > (now - v->phase_start_us)
                            ? (uint32_t)((v->prompt_timeout_us - (now - v->phase_start_us)) / 1000000u)
                            : 0;
        gfx_textf(10, 130, C_DIM, C_BG, 1, 460, TXT_ADK_VAL_TIMEOUT,
                  (unsigned long)(v->phase == ADKV_PROMPT ? left : 0));
    } else if (v->phase == ADKV_RELEASED_PERIOD) {
        uint32_t left = (uint32_t)((v->released_period_us - (now - v->phase_start_us)) / 1000000u);
        gfx_textf(10, 40, C_FG, C_BG, 1, 460, TXT_ADK_VAL_ALL_DONE, v->n_prompts);
        gfx_textf(10, 70, C_ACCENT, C_BG, 3, 460, TXT_ADK_VAL_HANDS_OFF, (unsigned long)left + 1);
        gfx_text(10, 130, TXT_ADK_VAL_EXTRA_NOTE, C_DIM, C_BG, 1, 460);
    }
    uint32_t rec = 0, wrong = 0, miss = 0;
    for (int k = 1; k < ADK_NSTATES; k++) {
        rec += v->recognized[k];
        wrong += v->wrong[k];
        miss += v->missed[k];
    }
    gfx_textf(10, 160, C_FG, C_BG, 1, 460, TXT_ADK_VAL_COUNTS,
              (unsigned long)rec, (unsigned long)wrong, (unsigned long)miss, v->extra_events,
              v->unknown_faults);
    gfx_textf(10, 180, C_DIM, C_BG, 1, 460, TXT_ADK_VAL_LAST, s_last_event);
}

static void draw_vresult(void)
{
    adk_validation_t *v = &s_val;
    const adk_cal_t *c = &s_cal[s_ch];
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_VRESULT);
    gfx_text(6, 34, TXT_ADK_VR_HEAD, C_ACCENT, C_BG, 1, 470);
    for (int t = 1; t < ADK_NSTATES; t++) {
        uint32_t mean = v->latency_n[t] ? (uint32_t)(v->latency_sum_us[t] / v->latency_n[t] / 1000u) : 0;
        char lb[32];
        gfx_textf(6, 34 + t * 18, C_FG, C_BG, 1, 470,
                  "%s %4u%4u%4u%4u%4u%5u | %2u/%-2u %3u  %3lu/%-3lu",
                  col_label(lb, sizeof(lb), c, (uint8_t)t), v->confusion[t][1], v->confusion[t][2],
                  v->confusion[t][3], v->confusion[t][4], v->confusion[t][5],
                  v->confusion[t][ADKV_COL_MISS], v->recognized[t], v->per_key, v->wrong[t],
                  (unsigned long)mean, (unsigned long)(v->latency_max_us[t] / 1000u));
    }
    gfx_textf(6, 146, C_FG, C_BG, 1, 470, TXT_ADK_VR_EXTRA,
              v->extra_events, CFG_ADK_VALID_RELEASED_S, v->released_extra, v->unknown_faults);
    bool pass = adkv_passed(v);
    gfx_text(6, 170, pass ? TXT_ADK_VR_PASS : TXT_ADK_VR_FAIL, pass ? C_GREEN : C_RED, C_BG, 1,
             470);
    gfx_text(6, 192, TXT_ADK_VR_LAT, C_DIM, C_BG, 1, 470);
    ui_draw_btns(k_done_btn, 1);
}

static void val_finish(void)
{
    s_val_active = false;
    adk_validation_t *v = &s_val;
    bool pass = adkv_passed(v);
    uint32_t rec = 0, wrong = 0, miss = 0;
    for (int k = 1; k < ADK_NSTATES; k++) {
        rec += v->recognized[k];
        wrong += v->wrong[k];
        miss += v->missed[k];
    }
    results_set(T_ADKEY_VALID, pass ? TS_PASS : TS_FAIL, app_uptime_ms(),
                TXT_ADK_R_VALID, (unsigned long)rec, v->n_prompts,
                (unsigned long)wrong, (unsigned long)miss, v->extra_events);
    results_detail(T_ADKEY_VALID, TXT_ADK_R_VALID_DETAIL,
                   v->unknown_faults, v->released_extra, s_cal[s_ch].debounce_ms);
    s_view = V_VRESULT;
    draw_vresult();
}

/* ---------------------------------------------------------- interference */
static void if_stats(int k, float *mean, float *sd)
{
    *mean = s_if.n[k] ? (float)(s_if.sum[k] / s_if.n[k]) : 0;
    double var = s_if.n[k] ? s_if.sum2[k] / s_if.n[k] - (double)*mean * *mean : 0;
    *sd = var > 0 ? (float)sqrt(var) : 0;
}

static void if_start(void)
{
    memset(&s_if, 0, sizeof(s_if));
    s_if.mn[0] = s_if.mn[1] = 0xFFFF;
    s_if.phase = IF_BASE;
    s_if.end = time_us_64() + 10000000u;
    s_if.sd = (app_sd_state() == SDS_MOUNTED);
    results_set(T_ADKEY_INTERF, TS_RUNNING, app_uptime_ms(), "%s", TXT_ADK_R_BASELINE);
    s_view = V_INTERF;
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_INTERF);
    gfx_text(10, 40, TXT_ADK_IF_HANDS_OFF, C_ACCENT, C_BG, 1, 0);
    gfx_text(10, 58, TXT_ADK_IF_PLAN, C_FG, C_BG, 1, 0);
    gfx_textf(10, 76, C_FG, C_BG, 1, 0, TXT_ADK_IF_AND, s_if.sd ? TXT_ADK_IF_SD_LOAD : TXT_ADK_IF_NO_SD);
}

static void if_tick(uint64_t now)
{
    if (s_if.phase == IF_BASE) {
        gfx_textf(10, 110, C_FG, C_BG, 2, 300, TXT_ADK_IF_BASELINE,
                  (unsigned long)((s_if.end - now) / 1000000u) + 1);
        if (now >= s_if.end) {
            s_if.phase = IF_LOAD;
            s_if.end = now + 10000000u;
            results_set(T_ADKEY_INTERF, TS_RUNNING, app_uptime_ms(), "%s", TXT_ADK_R_LOAD);
        }
        return;
    }
    if (s_if.phase == IF_LOAD) {
        /* heavy redraw: 300x80 block, alternating colours every frame */
        lcd_fill_rect(90, 160, 300, 80, (s_if.frames & 1) ? C_ACCENT : C_DIM);
        s_if.frames++;
        if (s_if.sd) {
            if (!sdc_busy(&s_if.job)) {
                if (s_if.job.stage != SDC_IDLE) {
                    if (sdc_passed(&s_if.job)) s_if.sd_cycles++;
                    else s_if.sd_fail++;
                    fs_unlink(s_if.job.path);
                }
                char path[32];
                if (sd_new_test_path(path, sizeof(path)) == 0) {
                    sdc_io_t io;
                    sd_io_for_handle(&io, 1);
                    sdc_begin(&s_if.job, &io, path, (uint32_t)now, 32 * 1024, sizeof(s_if_buf),
                              s_if_buf, s_if_exp, now);
                } else {
                    s_if.sd_fail++;
                    s_if.sd = false;
                }
            } else {
                sdc_step(&s_if.job, now);
            }
        }
        gfx_textf(10, 110, C_FG, C_BG, 2, 300, TXT_ADK_IF_LOAD,
                  (unsigned long)((s_if.end - now) / 1000000u) + 1);
        if (now >= s_if.end) {
            if (sdc_busy(&s_if.job)) {
                sdc_cancel(&s_if.job, now);
            }
            if (s_if.job.stage != SDC_IDLE) {
                fs_unlink(s_if.job.path);
            }
            s_if.phase = IF_DONE;
            float m0, s0, m1, s1;
            if_stats(0, &m0, &s0);
            if_stats(1, &m1, &s1);
            const adk_cal_t *c = &s_cal[s_ch];
            const adk_state_cal_t *rel = &c->st[ADK_RELEASED];
            bool within = c->valid && s_if.mn[1] >= rel->acc_lo && s_if.mx[1] <= rel->acc_hi &&
                          s_if.mn[0] >= rel->acc_lo && s_if.mx[0] <= rel->acc_hi;
            bool pass = within && s_if.events[0] == 0 && s_if.events[1] == 0 && s_if.sd_fail == 0;
            snprintf(s_if_summary, sizeof(s_if_summary),
                     "base %u-%u m%.1f sd%.2f | load %u-%u m%.1f sd%.2f | ev %lu/%lu sd %lu ok %lu fail",
                     s_if.mn[0], s_if.mx[0], (double)m0, (double)s0, s_if.mn[1], s_if.mx[1],
                     (double)m1, (double)s1, (unsigned long)s_if.events[0],
                     (unsigned long)s_if.events[1], (unsigned long)s_if.sd_cycles,
                     (unsigned long)s_if.sd_fail);
            snprintf(s_if_text, sizeof(s_if_text), TXT_ADK_IF_SUMMARY,
                     s_if.mn[0], s_if.mx[0], (double)m0, (double)s0, s_if.mn[1], s_if.mx[1],
                     (double)m1, (double)s1, (unsigned long)s_if.events[0],
                     (unsigned long)s_if.events[1], (unsigned long)s_if.sd_cycles,
                     (unsigned long)s_if.sd_fail);
            results_set(T_ADKEY_INTERF, pass ? TS_PASS : TS_FAIL, app_uptime_ms(), "%s",
                        pass ? (s_if.sd ? TXT_ADK_R_NO_EFFECT_SD : TXT_ADK_R_NO_EFFECT)
                             : TXT_ADK_R_IF_FAIL);
            results_detail(T_ADKEY_INTERF, "%s", s_if_text);
            lcd_fill_screen(C_BG);
            header(TXT_ADK_H_IF_RESULT);
            gfx_textf(10, 40, C_FG, C_BG, 1, 460, TXT_ADK_IF_BASE_LINE,
                      s_if.mn[0], s_if.mx[0], (double)m0, (double)s0, (unsigned long)s_if.events[0]);
            gfx_textf(10, 60, C_FG, C_BG, 1, 460, TXT_ADK_IF_LOAD_LINE,
                      s_if.mn[1], s_if.mx[1], (double)m1, (double)s1, (unsigned long)s_if.events[1]);
            gfx_textf(10, 80, C_FG, C_BG, 1, 460, TXT_ADK_IF_FRAMES,
                      (unsigned long)s_if.frames, (unsigned long)s_if.sd_cycles,
                      (unsigned long)s_if.sd_fail, s_if.sd ? "" : TXT_ADK_IF_NO_CARD);
            gfx_textf(10, 100, C_FG, C_BG, 1, 460, TXT_ADK_IF_WINDOW,
                      rel->acc_lo, rel->acc_hi, c->valid ? TXT_ADK_IF_CAL_VALID : TXT_ADK_IF_CAL_INVALID);
            gfx_text(10, 130, pass ? TXT_ST_PASS : TXT_ST_FAIL, pass ? C_GREEN : C_RED, C_BG, 2, 0);
            ui_draw_btns(k_done_btn, 1);
        }
    }
}

static void draw_cmp_result(void)
{
    const adk_cal_t *c = &s_cal[s_ch];
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_CMP_RESULT);
    gfx_text(6, 34, TXT_ADK_CMP_HEAD, C_ACCENT, C_BG, 1, 470);
    bool all = c->valid;
    for (int s = 0; s < ADK_NSTATES; s++) {
        const adk_state_cal_t *sc = &c->st[s];
        const stats_summary_t *n = &s_cmp_caps.s[s][0];
        bool ok = c->valid && s_cmp_caps.n[s] && n->min >= sc->acc_lo && n->max <= sc->acc_hi;
        all = all && ok;
        char lb[32];
        /* 56 columns: fits the 58 of the line */
        gfx_textf(6, 54 + s * 18, ok ? C_FG : C_RED, C_BG, 1, 470,
                  "%s %6.1f %4.1f %4u-%-4u %6.1f %4.1f %4u-%-4u %s",
                  col_label(lb, sizeof(lb), c, (uint8_t)s), (double)sc->center, (double)sc->std,
                  sc->acc_lo, sc->acc_hi, (double)n->median, (double)n->std, n->min, n->max,
                  ok ? TXT_ADK_CMP_YES : TXT_ADK_CMP_NO);
    }
    gfx_text(6, 172, all ? TXT_ADK_CMP_PASS : TXT_ADK_CMP_FAIL, all ? C_GREEN : C_RED, C_BG, 1,
             470);
    results_set(T_ADKEY_REPEAT, all ? TS_PASS : TS_FAIL, app_uptime_ms(), "%s",
                all ? TXT_ADK_R_CMP_PASS : TXT_ADK_R_CMP_FAIL);
    ui_draw_btns(k_done_btn, 1);
}

/* ------------------------------------------------------------------ setup */
static void build_setup(void)
{
    s_nsetup = 0;
    for (int k = 1; k < ADK_NSTATES; k++) {
        s_setup_btns[s_nsetup++] =
            (ui_btn_t){{(int16_t)(4 + (k - 1) * 95), 54, 91, 40}, adk_label_name(s_labels[k]),
                       B_LABEL0 + k};
    }
    s_setup_btns[s_nsetup++] = (ui_btn_t){{4, 120, 472, 36}, adk_supply_text(s_supply), B_SUPPLY};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{4, 180, 70, 36}, "-10", B_VMINUS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{164, 180, 70, 36}, "+10", B_VPLUS};
    s_setup_btns[s_nsetup++] =
        (ui_btn_t){{240, 180, 236, 36}, s_vref_measured ? TXT_ADK_SET_VMEAS : TXT_ADK_SET_VNOM,
                   B_VMEAS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{4, 240, 50, 36}, "-", B_CMINUS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{124, 240, 50, 36}, "+", B_CPLUS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{240, 240, 50, 36}, "-", B_DBMINUS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{360, 240, 50, 36}, "+", B_DBPLUS};
    s_setup_btns[s_nsetup++] = (ui_btn_t){{364, 284, 112, 34}, TXT_ADK_BTN_DONE, B_DONE};
}

static void draw_setup(void)
{
    build_setup();
    lcd_fill_screen(C_BG);
    header(TXT_ADK_H_SETUP);
    gfx_text(6, 36, TXT_ADK_SET_LABELS, C_FG, C_BG, 1, 0);
    gfx_text(6, 102, TXT_ADK_SET_SUPPLY, C_FG, C_BG, 1, 0);
    gfx_text(6, 162, TXT_ADK_SET_VREF, C_FG, C_BG, 1, 0);
    gfx_textf(80, 190, C_ACCENT, C_BG, 1, 80, TXT_ADK_SET_MV, s_vref_mv);
    gfx_text(6, 222, TXT_ADK_SET_CAPS, C_FG, C_BG, 1, 160);
    gfx_text(174, 222, TXT_ADK_SET_DEBOUNCE, C_FG, C_BG, 1, 0);
    gfx_textf(60, 250, C_ACCENT, C_BG, 1, 60, "%u", s_caps_per_state);
    gfx_textf(296, 250, C_ACCENT, C_BG, 1, 60, TXT_ADK_SET_MS, s_debounce_ms);
    ui_draw_btns(s_setup_btns, s_nsetup);
}

/* -------------------------------------------------------------- page glue */
static void enter(void)
{
    s_view = V_LIVE;
    draw_live_static();
    s_next_draw = 0;
}

static void leave(void)
{
    if (s_cap.phase != CAP_IDLE) {
        s_cap.phase = CAP_IDLE;
        results_set(s_cap.compare ? T_ADKEY_REPEAT : T_ADKEY_CAL, TS_NOT_RUN, app_uptime_ms(),
                    "%s", TXT_ADK_R_ABORTED);
    }
    if (s_val_active) {
        s_val_active = false;
        results_set(T_ADKEY_VALID, TS_NOT_RUN, app_uptime_ms(), "%s", TXT_ADK_R_ABORTED);
    }
    if (s_if.phase == IF_BASE || s_if.phase == IF_LOAD) {
        if (sdc_busy(&s_if.job)) sdc_cancel(&s_if.job, time_us_64());
        if (s_if.job.stage != SDC_IDLE) fs_unlink(s_if.job.path);
        s_if.phase = IF_IDLE;
        results_set(T_ADKEY_INTERF, TS_NOT_RUN, app_uptime_ms(), "%s", TXT_ADK_R_ABORTED);
    }
}

static void tick(uint64_t now)
{
    switch (s_view) {
    case V_LIVE:
        ui_header_clock(now);
        if (now >= s_next_draw) {
            s_next_draw = now + 200000u; /* 5 Hz UI refresh */
            draw_live_values();
        }
        break;
    case V_CAPTURE:
        if (s_cap.phase == CAP_SETTLE || s_cap.phase == CAP_RUN) {
            if (now >= s_next_draw) {
                s_next_draw = now + 100000u;
                int w = (int)(460u * s_cap.n / CFG_ADK_CAPTURE_SAMPLES);
                lcd_fill_rect(10, 214, w, 10, C_FG);
                /* over the "settle ..." line: a line lower it cut that one in half */
                gfx_textf(10, 190, C_FG, C_BG, 1, 460, TXT_ADK_CAP_PROGRESS,
                          s_cap.phase == CAP_SETTLE ? TXT_ADK_SETTLING : TXT_ADK_CAPTURING, s_cap.n,
                          CFG_ADK_CAPTURE_SAMPLES, s_last_raw);
            }
        } else if (s_cap.phase == CAP_REVIEW && s_next_draw != 1) {
            s_next_draw = 1;
            cap_draw_review();
        }
        break;
    case V_VALIDATE:
        if (s_val.phase == ADKV_DONE) {
            val_finish();
            break;
        }
        if (now >= s_next_draw || (int)s_val.idx != s_last_val_idx ||
            (int)s_val.phase != s_last_val_phase) {
            if ((int)s_val.phase != s_last_val_phase || (int)s_val.idx != s_last_val_idx) {
                lcd_fill_rect(0, 64, LCD_W, 64, C_BG);
            }
            s_last_val_idx = s_val.idx;
            s_last_val_phase = s_val.phase;
            s_next_draw = now + 250000u;
            val_update(now);
        }
        break;
    case V_INTERF:
        if (s_if.phase != IF_DONE) if_tick(now);
        break;
    default:
        ui_header_clock(now);
        break;
    }
}

static void touch(const touch_ev_t *ev)
{
    bool back = ui_back_pressed(ev);
    int id;
    switch (s_view) {
    case V_LIVE:
        if (back) {
            ui_goto(&page_menu);
            return;
        }
        id = ui_btn_event(k_live_btns, 4, ev);
        if (id == B_CAL) {
            cap_start(false);
        } else if (id == B_VAL) {
            if (!s_cal[s_ch].valid) {
                /* free line between the log line and the chart: the footer
                 * line is under the buttons */
                gfx_text(4, 178, TXT_ADK_F_VAL_NEEDS_CAL, C_ACCENT, C_BG, 1, 472);
                results_set(T_ADKEY_VALID, TS_BLOCKED, app_uptime_ms(), "%s", TXT_ADK_R_NO_VALID_CAL);
                return;
            }
            classifier_reset();
            adkv_start(&s_val, CFG_ADK_VALID_PRESSES, (uint32_t)time_us_64(),
                       CFG_ADK_PROMPT_TIMEOUT_S * 1000u, CFG_ADK_VALID_RELEASED_S * 1000u,
                       time_us_64());
            s_val_active = true;
            s_last_val_idx = s_last_val_phase = -1;
            results_set(T_ADKEY_VALID, TS_RUNNING, app_uptime_ms(), "%s", TXT_ADK_R_PROMPTS);
            s_view = V_VALIDATE;
            val_draw();
        } else if (id == B_SETUP) {
            s_view = V_SETUP;
            draw_setup();
        } else if (id == B_MORE) {
            s_view = V_MORE;
            lcd_fill_screen(C_BG);
            header(TXT_ADK_H_MORE);
            ui_draw_btns(k_more_btns, 6);
            char t[256]; /* UTF-8 */
            snprintf(t, sizeof(t), TXT_ADK_MORE_IF, s_if_text);
            text_2lines(10, 210, t, C_DIM, 57, 460);
            gfx_textf(10, 246, C_DIM, C_BG, 1, 460, TXT_ADK_MORE_LOG,
                      (unsigned long)s_log_n, CFG_ADK_LOG_ENTRIES,
                      s_log_live ? TXT_ADK_MORE_LIVE_ON : TXT_ADK_MORE_LIVE_OFF);
        }
        return;
    case V_CAPTURE:
        if (back) {
            leave();
            enter();
            return;
        }
        if (s_cap.phase == CAP_PROMPT) {
            id = ui_btn_event(k_prompt_btns, 2, ev);
            if (id == B_START) {
                s_cap.phase = CAP_SETTLE;
                s_cap.n = 0;
                s_cap.settle_end = time_us_64() + CFG_ADK_SETTLE_MS * 1000u;
                s_next_draw = 0;
            } else if (id == B_ABORT) {
                leave();
                enter();
            }
        } else if (s_cap.phase == CAP_REVIEW) {
            id = ui_btn_event(k_review_btns, 3, ev);
            if (id == B_ACCEPT) {
                s_next_draw = 0;
                cap_accept();
            } else if (id == B_RETRY) {
                s_next_draw = 0;
                s_cap.phase = CAP_PROMPT;
                cap_draw_prompt();
            } else if (id == B_ABORT) {
                leave();
                enter();
            }
        }
        return;
    case V_DERIVED:
        if (back) {
            enter();
            return;
        }
        id = ui_btn_event(k_derived_btns, 4, ev);
        if (id == B_SAVE) {
            /* messages in the "saved" line: the footer line is under the buttons */
            if (!s_cal[s_ch].valid) {
                gfx_text(6, 260, TXT_ADK_F_INVALID_NOT_SAVED, C_RED, C_BG, 1, 468);
                return;
            }
            persist_status_t ps = persist_save((persist_slot_t)(PERSIST_SLOT_ADKEY0 + s_ch),
                                               ADK_MAGIC, ADK_CAL_SCHEMA, &s_cal[s_ch],
                                               sizeof(s_cal[s_ch]));
            s_saved[s_ch] = (ps == PERSIST_OK);
            if (s_saved[s_ch]) {
                s_boot_ps[s_ch] = PERSIST_OK;
                results_set(T_ADKEY_CAL, TS_PASS, app_uptime_ms(), TXT_ADK_R_SAVED,
                            (unsigned long)adk_cal_crc(&s_cal[s_ch]));
            }
            draw_derived();
            gfx_text(6, 260, s_saved[s_ch] ? TXT_ADK_F_SAVED : persist_text(ps),
                     s_saved[s_ch] ? C_GREEN : C_RED, C_BG, 1, 468);
        } else if (id == B_CCODE) {
            s_view = V_CCODE;
            s_ccode_off = 0;
            draw_ccode();
        } else if (id == B_REDO) {
            cap_start(false);
        } else if (id == B_DONE) {
            enter();
        }
        return;
    case V_CCODE:
        if (back || ui_btn_event(k_done_btn, 1, ev) == B_DONE) {
            s_view = V_DERIVED;
            draw_derived();
        } else if (ev->type == TE_UP && ev->y > HEADER_H && ev->y < 280) {
            s_ccode_off += 12;
            draw_ccode();
        }
        return;
    case V_VALIDATE:
        if (back) {
            leave();
            enter();
            return;
        }
        id = ui_btn_event(k_val_btns, 2, ev);
        if (id == B_SKIP) {
            adkv_skip(&s_val, time_us_64());
        } else if (id == B_ABORT) {
            leave();
            enter();
        }
        return;
    case V_VRESULT:
    case V_CMP_RESULT:
        if (back || ui_btn_event(k_done_btn, 1, ev) == B_DONE) {
            enter();
        }
        return;
    case V_INTERF:
        if (back) {
            leave();
            enter();
            return;
        }
        if (s_if.phase == IF_DONE && ui_btn_event(k_done_btn, 1, ev) == B_DONE) {
            s_if.phase = IF_IDLE;
            enter();
        }
        return;
    case V_MORE:
        if (back) {
            enter();
            return;
        }
        id = ui_btn_event(k_more_btns, 6, ev);
        if (id == B_INTERF) {
            if (!s_cal[s_ch].valid) {
                results_set(T_ADKEY_INTERF, TS_BLOCKED, app_uptime_ms(), "%s", TXT_ADK_R_NO_VALID_CAL);
                ui_footer(TXT_ADK_F_IF_NEEDS_CAL, C_ACCENT);
                return;
            }
            if_start();
        } else if (id == B_COMPARE) {
            if (!s_cal[s_ch].valid || !s_saved[s_ch]) {
                results_set(T_ADKEY_REPEAT, TS_BLOCKED, app_uptime_ms(), "%s", TXT_ADK_R_NO_SAVED_CAL);
                ui_footer(TXT_ADK_F_CMP_NEEDS_CAL, C_ACCENT);
                return;
            }
            cap_start(true);
        } else if (id == B_ERASE) {
            adk_rt_erase_saved();
            ui_footer(TXT_ADK_F_ERASED, C_ACCENT);
        } else if (id == B_CLRLOG) {
            s_log_n = 0;
            s_log_dropped = 0;
            ui_footer(TXT_ADK_F_LOG_CLEARED, C_DIM);
        } else if (id == B_LOGLIVE) {
            s_log_live = !s_log_live;
            ui_footer(s_log_live ? TXT_ADK_F_LIVE_ON : TXT_ADK_F_LIVE_OFF, C_DIM);
        } else if (id == B_CHSW) {
            if (!adcs_ch1_enabled()) {
                ui_footer(TXT_ADK_F_CH1_OFF, C_ACCENT);
                return;
            }
            s_ch ^= 1u;
            classifier_reset();
            s_ring_count = 0;
            ui_footer(s_ch ? TXT_ADK_F_ACTIVE1 : TXT_ADK_F_ACTIVE0, C_DIM);
        }
        return;
    case V_SETUP:
        if (back) {
            enter();
            return;
        }
        id = ui_btn_event(s_setup_btns, s_nsetup, ev);
        if (id < 0) return;
        if (id > B_LABEL0 && id < B_LABEL0 + ADK_NSTATES) {
            int k = id - B_LABEL0;
            uint8_t nl = s_labels[k];
            nl = (uint8_t)(nl + 1 >= adk_label_count() ? 1 : nl + 1);
            s_labels[k] = nl;
            s_cal[s_ch].st[k].label = nl; /* rename only; boundaries unchanged */
            s_saved[s_ch] = false;
        } else if (id == B_SUPPLY) {
            s_supply = (uint8_t)((s_supply + 1) % adk_supply_count());
        } else if (id == B_VMINUS && s_vref_mv > 3000) {
            s_vref_mv -= 10;
        } else if (id == B_VPLUS && s_vref_mv < 3600) {
            s_vref_mv += 10;
        } else if (id == B_VMEAS) {
            s_vref_measured = !s_vref_measured;
        } else if (id == B_CMINUS && s_caps_per_state > 3) {
            s_caps_per_state--;
        } else if (id == B_CPLUS && s_caps_per_state < ADK_MAX_CAPS) {
            s_caps_per_state++;
        } else if (id == B_DBMINUS && s_debounce_ms > 10) {
            s_debounce_ms -= 5;
        } else if (id == B_DBPLUS && s_debounce_ms < 60) {
            s_debounce_ms += 5;
        } else if (id == B_DONE) {
            if (s_cal[s_ch].valid && s_cal[s_ch].debounce_ms != s_debounce_ms) {
                s_cal[s_ch].debounce_ms = s_debounce_ms;
                s_saved[s_ch] = false;
                classifier_reset();
            }
            enter();
            return;
        }
        draw_setup();
        return;
    }
}

const page_t page_adkey = {"adkey", enter, leave, tick, touch};
