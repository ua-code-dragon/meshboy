/* AD KEY logic tests. ALL ADC DATA HERE IS SIMULATED (synthetic clusters),
 * not physical measurements. */
#include "testfw.h"
#include "../src/core/adkey.h"

static uint32_t rng = 12345;
static uint32_t xr(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
/* approx. gaussian via sum of 4 uniforms */
static int noise(int amp) {
    int s = 0;
    for (int i = 0; i < 4; i++) s += (int)(xr() % (2 * amp + 1)) - amp;
    return s / 2;
}
static uint16_t clamp12(int v) { return (uint16_t)(v < 0 ? 0 : v > 4095 ? 4095 : v); }

/* SIMULATED module: released is NOT the highest code on purpose */
static const int k_center[ADK_NSTATES] = {2600, 0, 640, 1320, 1980, 3300};

static void make_capture(int center, int amp, int n, stats_summary_t *s)
{
    static uint16_t buf[1000], sc[1000];
    for (int i = 0; i < n; i++) buf[i] = clamp12(center + noise(amp));
    stats_compute_u16(buf, (uint32_t)n, sc, 2, 4093, s);
}

static void build_cal(adk_cal_t *cal, adk_capture_set_t *cs, int amp, int n)
{
    memset(cal, 0, sizeof(*cal));
    cal->schema = ADK_CAL_SCHEMA;
    cal->gpio = 26; cal->channel = 0; cal->resolution_bits = 12; cal->filter_win = 5;
    cal->rate_hz = 200; cal->debounce_ms = 30; cal->unknown_timeout_ms = 250;
    cal->settle_ms = 250; cal->vref_mv = 3300;
    strcpy(cal->build_id, "TEST");
    for (int s = 1; s < ADK_NSTATES; s++) cal->st[s].label = (uint8_t)s;
    adk_capture_set_clear(cs);
    uint16_t id = 0;
    for (int s = 0; s < ADK_NSTATES; s++)
        for (int c = 0; c < 3; c++) {
            stats_summary_t st;
            make_capture(k_center[s], amp, n, &st);
            CHECK(adk_capture_add(cs, (uint8_t)s, id++, &st));
        }
}

static void test_derive_ok(void)
{
    adk_cal_t cal; adk_capture_set_t cs; adk_derive_params_t p;
    adk_default_params(&p);
    build_cal(&cal, &cs, 6, 400);
    CHECK_EQ_INT(adk_derive(&cs, &p, &cal), ADK_OK);
    CHECK(cal.valid);
    /* ascending order: K1(0) K2 K3 K4 RELEASED K5 */
    CHECK_EQ_INT(cal.order[0], 1);
    CHECK_EQ_INT(cal.order[4], ADK_RELEASED);
    CHECK_EQ_INT(cal.order[5], 5);
    for (int i = 0; i < ADK_NSTATES - 1; i++) {
        const adk_state_cal_t *a = &cal.st[cal.order[i]], *b = &cal.st[cal.order[i + 1]];
        CHECK(a->acc_hi < b->acc_lo);                      /* guard band exists */
        CHECK(a->acc_hi + cal.hyst_codes < b->acc_lo);     /* hysteresis stays in guard */
        CHECK(a->obs_max <= a->acc_hi && b->obs_min >= b->acc_lo);
        CHECK(cal.boundary[i] > a->acc_hi && cal.boundary[i] < b->acc_lo);
    }
    CHECK_EQ_INT(cal.st[1].acc_lo, 0);
    CHECK(cal.hyst_codes > 0 && cal.hyst_codes <= p.hyst_max);
    /* instant classification */
    CHECK_EQ_INT(adk_classify_instant(&cal, 2600, ADK_NONE), ADK_RELEASED);
    CHECK_EQ_INT(adk_classify_instant(&cal, 0, ADK_NONE), 1);
    CHECK_EQ_INT(adk_classify_instant(&cal, cal.boundary[0], ADK_NONE), ADK_UNKNOWN);
    CHECK_EQ_INT(adk_classify_instant(&cal, 4095, ADK_NONE), ADK_UNKNOWN); /* above K5 window */
    /* hysteresis: just outside window but inside widened window keeps state */
    uint16_t edge = (uint16_t)(cal.st[2].acc_hi + 1);
    CHECK_EQ_INT(adk_classify_instant(&cal, edge, ADK_NONE), ADK_UNKNOWN);
    CHECK_EQ_INT(adk_classify_instant(&cal, edge, 2), 2);
    /* JSON / C export */
    static char json[4096], c[2048];
    size_t n = adk_cal_to_json(&cal, adk_cal_crc(&cal), json, sizeof(json));
    CHECK(n > 500 && n < sizeof(json) - 1);
    CHECK(strstr(json, "\"schema\": \"meshboy.adkey.calibration\"") != NULL);
    CHECK(strstr(json, "\"valid\": true") != NULL);
    CHECK(strstr(json, "\"integrity\"") != NULL);
    CHECK(strstr(json, "\"label\": \"RELEASED\"") != NULL);
    n = adk_cal_to_c(&cal, c, sizeof(c));
    CHECK(strstr(c, "ADKEY_WINDOWS[6]") != NULL);
    /* truncation is safe */
    char tiny[16];
    n = adk_cal_to_json(&cal, 0, tiny, sizeof(tiny));
    CHECK(n <= 15 && tiny[15 > n ? n : 15] == '\0');
    /* integrity changes with content */
    uint32_t c1 = adk_cal_crc(&cal);
    cal.st[3].acc_hi++;
    CHECK(adk_cal_crc(&cal) != c1);
}

static void test_derive_failures(void)
{
    adk_cal_t cal; adk_capture_set_t cs; adk_derive_params_t p;
    adk_default_params(&p);
    /* missing captures */
    build_cal(&cal, &cs, 6, 400);
    cs.n[3] = 2;
    CHECK_EQ_INT(adk_derive(&cs, &p, &cal), ADK_ERR_MISSING_CAPTURES);
    CHECK(!cal.valid);
    CHECK_EQ_INT(cal.bad_a, 3);
    /* too few samples */
    build_cal(&cal, &cs, 6, 399);
    CHECK_EQ_INT(adk_derive(&cs, &p, &cal), ADK_ERR_TOO_FEW_SAMPLES);
    /* overlap: K3 capture accidentally spans K2 */
    build_cal(&cal, &cs, 6, 400);
    cs.s[3][1].min = 600;
    CHECK_EQ_INT(adk_derive(&cs, &p, &cal), ADK_ERR_OVERLAP);
    CHECK(!cal.valid);
    CHECK((cal.bad_a == 2 && cal.bad_b == 3) || (cal.bad_a == 3 && cal.bad_b == 2));
    CHECK_EQ_INT(adk_classify_instant(&cal, 2600, ADK_NONE), ADK_UNKNOWN); /* invalid -> UNKNOWN */
    /* insufficient gap from very noisy clusters */
    build_cal(&cal, &cs, 150, 400);
    adk_result_t r = adk_derive(&cs, &p, &cal);
    CHECK(r == ADK_ERR_GAP_TOO_SMALL || r == ADK_ERR_OVERLAP);
}

static int feed_hold(adk_classifier_t *c, uint16_t code, int ms, uint64_t *t, adk_event_t *log, int *nlog)
{
    int total = 0;
    for (int i = 0; i < ms / 5; i++) {
        adk_event_t ev[2];
        int n = adk_classifier_feed(c, code, *t, ev, 2);
        for (int k = 0; k < n; k++) log[(*nlog)++] = ev[k];
        total += n;
        *t += 5000;
    }
    return total;
}

static void test_classifier_events(void)
{
    adk_cal_t cal; adk_capture_set_t cs; adk_derive_params_t p;
    adk_default_params(&p);
    build_cal(&cal, &cs, 6, 400);
    CHECK_EQ_INT(adk_derive(&cs, &p, &cal), ADK_OK);
    adk_classifier_t c;
    adk_classifier_init(&c, &cal);
    adk_event_t log[64];
    int nlog = 0;
    uint64_t t = 1000000;
    feed_hold(&c, 2600, 200, &t, log, &nlog);   /* settle at RELEASED: no event */
    CHECK_EQ_INT(nlog, 0);
    CHECK_EQ_INT(c.stable, ADK_RELEASED);
    /* bounce shorter than debounce (2 samples = 10 ms) is ignored */
    feed_hold(&c, 1320, 10, &t, log, &nlog);
    feed_hold(&c, 2600, 50, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 0);
    /* a held key emits exactly one PRESS, release exactly one RELEASE */
    feed_hold(&c, 1320, 1000, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 1);
    CHECK_EQ_INT(log[0].type, ADK_EV_PRESS);
    CHECK_EQ_INT(log[0].state, 3);
    CHECK(log[0].latency_us >= 30000 && log[0].latency_us <= 40000);
    feed_hold(&c, 2600, 300, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 2);
    CHECK_EQ_INT(log[1].type, ADK_EV_RELEASE);
    CHECK_EQ_INT(log[1].state, 3);
    /* slow edge through the UNKNOWN guard band (shorter than timeout) */
    feed_hold(&c, cal.boundary[3], 60, &t, log, &nlog);
    feed_hold(&c, 1980, 200, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 3);
    CHECK_EQ_INT(log[2].type, ADK_EV_PRESS);
    CHECK_EQ_INT(log[2].state, 4);
    /* direct key-to-key change: RELEASE then PRESS */
    feed_hold(&c, 640, 100, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 5);
    CHECK(log[3].type == ADK_EV_RELEASE && log[3].state == 4);
    CHECK(log[4].type == ADK_EV_PRESS && log[4].state == 2);
    /* stuck in UNKNOWN longer than timeout: release + fault */
    feed_hold(&c, 4095, 400, &t, log, &nlog);
    CHECK_EQ_INT(nlog, 7);
    CHECK(log[5].type == ADK_EV_RELEASE && log[5].state == 2);
    CHECK_EQ_INT(log[6].type, ADK_EV_UNKNOWN_FAULT);
    feed_hold(&c, 2600, 100, &t, log, &nlog); /* recovery to RELEASED: no event */
    CHECK_EQ_INT(nlog, 7);
}

static void test_repeat_layer(void)
{
    adk_repeat_t r;
    adk_repeat_init(&r, 500, 150);
    adk_event_t e = {ADK_EV_PRESS, 2, 1000000, 0}, out;
    adk_repeat_on_event(&r, &e);
    CHECK(!adk_repeat_poll(&r, 1400000, &out));
    CHECK(adk_repeat_poll(&r, 1500000, &out));
    CHECK_EQ_INT(out.type, ADK_EV_REPEAT);
    CHECK(!adk_repeat_poll(&r, 1600000, &out));
    CHECK(adk_repeat_poll(&r, 1650000, &out));
    e.type = ADK_EV_RELEASE;
    adk_repeat_on_event(&r, &e);
    CHECK(!adk_repeat_poll(&r, 5000000, &out));
}

static void press(adk_validation_t *v, uint8_t key, uint64_t *t)
{
    adk_event_t e = {ADK_EV_PRESS, key, *t, 35000};
    adkv_on_event(v, &e, *t);
    *t += 200000;
    e.type = ADK_EV_RELEASE;
    e.t_us = *t;
    adkv_on_event(v, &e, *t);
    *t += 200000;
}

static void test_validation(void)
{
    adk_validation_t v;
    uint64_t t = 0;
    adkv_start(&v, 20, 777, 10000, 30000, t);
    CHECK_EQ_INT(v.n_prompts, 100);
    int count[ADK_NSTATES] = {0};
    for (int i = 0; i < v.n_prompts; i++) count[v.prompts[i]]++;
    for (int k = 1; k < ADK_NSTATES; k++) CHECK_EQ_INT(count[k], 20);
    while (adkv_current_prompt(&v) != ADK_NONE) press(&v, adkv_current_prompt(&v), &t);
    CHECK_EQ_INT(v.phase, ADKV_RELEASED_PERIOD);
    adkv_tick(&v, t + 29000000);
    CHECK_EQ_INT(v.phase, ADKV_RELEASED_PERIOD);
    adkv_tick(&v, t + 30000000);
    CHECK_EQ_INT(v.phase, ADKV_DONE);
    CHECK(adkv_passed(&v));
    CHECK_EQ_INT(v.confusion[3][3], 20);

    /* one wrong label + one miss + one extra -> FAIL with correct counts */
    adkv_start(&v, 20, 777, 10000, 30000, (t = 0));
    int i = 0;
    while (adkv_current_prompt(&v) != ADK_NONE) {
        uint8_t truth = adkv_current_prompt(&v);
        if (i == 5) {
            press(&v, (uint8_t)(truth % 5 + 1), &t); /* wrong key */
        } else if (i == 9) {
            t += 10000000; adkv_tick(&v, t);        /* timeout -> miss */
        } else {
            press(&v, truth, &t);
        }
        i++;
    }
    adk_event_t e = {ADK_EV_PRESS, 1, t, 0};
    adkv_on_event(&v, &e, t); /* press during the released period */
    adkv_tick(&v, t + 31000000);
    CHECK(!adkv_passed(&v));
    int wrong = 0, missed = 0;
    for (int k = 1; k < ADK_NSTATES; k++) { wrong += v.wrong[k]; missed += v.missed[k]; }
    CHECK_EQ_INT(wrong, 1);
    CHECK_EQ_INT(missed, 1);
    CHECK_EQ_INT(v.extra_events, 1);
    CHECK_EQ_INT(v.released_extra, 1);
    /* repeats are never scored */
    adkv_start(&v, 1, 1, 10000, 1000, (t = 0));
    adk_event_t rep = {ADK_EV_REPEAT, 1, 0, 0};
    adkv_on_event(&v, &rep, 0);
    CHECK_EQ_INT(v.phase, ADKV_PROMPT);
}

void suite_adkey(void)
{
    RUN(test_derive_ok);
    RUN(test_derive_failures);
    RUN(test_classifier_events);
    RUN(test_repeat_layer);
    RUN(test_validation);
}
