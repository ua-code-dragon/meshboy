#include "touch_input.h"
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>
#include "config.h"
#include "hal/persist.h"
#include "lang/lang.h"

static touch_raw_t s_raw;
static touch_cal_t s_cal;
static tin_cal_state_t s_state;
static bool s_down;
static int s_valid_run, s_empty_run;
static uint64_t s_next_poll, s_down_t;
static int16_t s_last_x, s_last_y;
static uint16_t s_lrx, s_lry, s_lrz;
static uint32_t s_downs, s_ups, s_polls;

void tin_init(void)
{
    touch_init();
    touch_cal_t c;
    persist_status_t ps = persist_load(PERSIST_SLOT_TOUCH, TOUCH_CAL_MAGIC, TOUCHCAL_VERSION, &c,
                                       sizeof(c), NULL);
    if (ps == PERSIST_OK && touchcal_record_valid(&c) && c.source == TCAL_SRC_USER) {
        s_cal = c;
        s_state = TIN_CAL_SAVED;
    } else {
        touchcal_vendor_default(&s_cal, CFG_TOUCH_Z_THRESHOLD);
        s_state = (ps == PERSIST_EMPTY) ? TIN_CAL_FALLBACK_MISSING : TIN_CAL_FALLBACK_CORRUPT;
    }
    if (s_cal.z_threshold < 50 || s_cal.z_threshold > 2000) {
        s_cal.z_threshold = CFG_TOUCH_Z_THRESHOLD;
    }
}

void tin_apply(uint16_t rx, uint16_t ry, int16_t *x, int16_t *y)
{
    float fx, fy;
    touchcal_apply(&s_cal.m, rx, ry, &fx, &fy);
    if (fx < -32000.0f) fx = -32000.0f;
    if (fx > 32000.0f) fx = 32000.0f;
    if (fy < -32000.0f) fy = -32000.0f;
    if (fy > 32000.0f) fy = 32000.0f;
    *x = (int16_t)lroundf(fx);
    *y = (int16_t)lroundf(fy);
}

static void fill(touch_ev_t *ev, touch_ev_type_t t, uint64_t now)
{
    ev->type = t;
    ev->x = s_last_x;
    ev->y = s_last_y;
    ev->rx = s_lrx;
    ev->ry = s_lry;
    ev->rz = s_lrz;
    ev->t_us = now;
    ev->hold_ms = (t == TE_DOWN) ? 0 : (uint32_t)((now - s_down_t) / 1000u);
}

bool tin_poll(uint64_t now_us, touch_ev_t *ev)
{
    if (now_us < s_next_poll) {
        return false;
    }
    s_next_poll = now_us + CFG_TOUCH_POLL_MS * 1000u;
    s_polls++;
    touch_read(&s_raw, s_cal.z_threshold, CFG_TOUCH_RAW_SPREAD_MAX);
    if (s_raw.pressed) {
        s_empty_run = 0;
        s_valid_run++;
        int16_t x, y;
        tin_apply(s_raw.x, s_raw.y, &x, &y);
        bool moved = (x != s_last_x || y != s_last_y);
        s_last_x = x;
        s_last_y = y;
        s_lrx = s_raw.x;
        s_lry = s_raw.y;
        s_lrz = s_raw.z;
        if (!s_down && s_valid_run >= CFG_TOUCH_PRESS_SAMPLES) {
            s_down = true;
            s_down_t = now_us;
            s_downs++;
            fill(ev, TE_DOWN, now_us);
            return true;
        }
        if (s_down && moved) {
            fill(ev, TE_MOVE, now_us);
            return true;
        }
        return false;
    }
    /* z below threshold, or inconsistent samples (counted as no contact) */
    if (s_raw.z <= s_cal.z_threshold) {
        s_valid_run = 0;
    }
    s_empty_run++;
    if (s_down && s_empty_run >= CFG_TOUCH_RELEASE_SAMPLES) {
        s_down = false;
        s_valid_run = 0;
        s_ups++;
        fill(ev, TE_UP, now_us);
        return true;
    }
    return false;
}

const touch_raw_t *tin_raw(void) { return &s_raw; }
bool tin_pressed(void) { return s_down; }
const touch_cal_t *tin_cal(void) { return &s_cal; }
tin_cal_state_t tin_cal_state(void) { return s_state; }
uint32_t tin_downs(void) { return s_downs; }
uint32_t tin_ups(void) { return s_ups; }
uint32_t tin_polls(void) { return s_polls; }

const char *tin_cal_state_name(void)
{
    switch (s_state) {
    case TIN_CAL_SAVED: return "CALIBRATED (saved)";
    case TIN_CAL_FALLBACK_MISSING: return "NOT CALIBRATED: vendor default";
    case TIN_CAL_FALLBACK_CORRUPT: return "CAL CORRUPT: vendor default";
    case TIN_CAL_UNSAVED: return "CALIBRATED (not saved)";
    }
    return "?";
}

const char *tin_cal_state_text(void)
{
    switch (s_state) {
    case TIN_CAL_SAVED: return TXT_TIN_SAVED;
    case TIN_CAL_FALLBACK_MISSING: return TXT_TIN_MISSING;
    case TIN_CAL_FALLBACK_CORRUPT: return TXT_TIN_CORRUPT;
    case TIN_CAL_UNSAVED: return TXT_TIN_UNSAVED;
    }
    return "?";
}

void tin_set_cal(const touch_cal_t *c, tin_cal_state_t st)
{
    s_cal = *c;
    s_state = st;
}

int tin_save_cal(void)
{
    persist_status_t ps = persist_save(PERSIST_SLOT_TOUCH, TOUCH_CAL_MAGIC, TOUCHCAL_VERSION,
                                       &s_cal, sizeof(s_cal));
    if (ps == PERSIST_OK) {
        s_state = TIN_CAL_SAVED;
    }
    return (int)ps;
}

int tin_erase_cal(void)
{
    int rc = (int)persist_erase(PERSIST_SLOT_TOUCH);
    touchcal_vendor_default(&s_cal, CFG_TOUCH_Z_THRESHOLD);
    s_state = TIN_CAL_FALLBACK_MISSING;
    return rc;
}
