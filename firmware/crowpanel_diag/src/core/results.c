#include "results.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "lang/lang.h"
#include "utf8.h"

static test_result_t s_res[T_COUNT];

static const char *const k_names[T_COUNT] = {
    [T_DISPLAY] = "Display patterns",
    [T_DISPLAY_SPEED] = "Display update rate",
    [T_BACKLIGHT] = "Backlight PWM",
    [T_BUZZER] = "Buzzer",
    [T_TOUCH_CAL] = "Touch calibration",
    [T_TOUCH_VERIFY] = "Touch 3x3 verify",
    [T_TOUCH_TRACE] = "Touch drag/hold/taps",
    [T_KEYBOARD] = "Keyboard UA/Latin",
    [T_SD] = "SD integrity",
    [T_DIGITAL_BTN] = "Digital buttons",
    [T_ADKEY_CAL] = "AD KEY calibration",
    [T_ADKEY_VALID] = "AD KEY validation",
    [T_ADKEY_INTERF] = "AD KEY interference",
    [T_ADKEY_REPEAT] = "AD KEY reset repeat",
    [T_RESET] = "Reset/persistence",
    [T_SOAK] = "Soak",
};

const char *results_status_name(test_status_t s)
{
    switch (s) {
    case TS_NOT_RUN: return "NOT RUN";
    case TS_RUNNING: return "RUNNING";
    case TS_PASS: return "PASS";
    case TS_FAIL: return "FAIL";
    case TS_BLOCKED: return "BLOCKED";
    case TS_SKIPPED: return "SKIPPED";
    }
    return "?";
}

const char *results_status_text(test_status_t s)
{
    switch (s) {
    case TS_NOT_RUN: return TXT_ST_NOT_RUN;
    case TS_RUNNING: return TXT_ST_RUNNING;
    case TS_PASS: return TXT_ST_PASS;
    case TS_FAIL: return TXT_ST_FAIL;
    case TS_BLOCKED: return TXT_ST_BLOCKED;
    case TS_SKIPPED: return TXT_ST_SKIPPED;
    }
    return "?";
}

const char *results_test_name(test_id_t id)
{
    return (id < T_COUNT) ? k_names[id] : "?";
}

/* the test names as the screen shows them */
static const char *const k_texts[T_COUNT] = {
    [T_DISPLAY] = TXT_TEST_DISPLAY,
    [T_DISPLAY_SPEED] = TXT_TEST_DISPLAY_SPEED,
    [T_BACKLIGHT] = TXT_TEST_BACKLIGHT,
    [T_BUZZER] = TXT_TEST_BUZZER,
    [T_TOUCH_CAL] = TXT_TEST_TOUCH_CAL,
    [T_TOUCH_VERIFY] = TXT_TEST_TOUCH_VERIFY,
    [T_TOUCH_TRACE] = TXT_TEST_TOUCH_TRACE,
    [T_KEYBOARD] = TXT_TEST_KEYBOARD,
    [T_SD] = TXT_TEST_SD,
    [T_DIGITAL_BTN] = TXT_TEST_DIGITAL_BTN,
    [T_ADKEY_CAL] = TXT_TEST_ADKEY_CAL,
    [T_ADKEY_VALID] = TXT_TEST_ADKEY_VALID,
    [T_ADKEY_INTERF] = TXT_TEST_ADKEY_INTERF,
    [T_ADKEY_REPEAT] = TXT_TEST_ADKEY_REPEAT,
    [T_RESET] = TXT_TEST_RESET,
    [T_SOAK] = TXT_TEST_SOAK,
};

const char *results_test_text(test_id_t id)
{
    return (id < T_COUNT) ? k_texts[id] : "?";
}

void results_init(void)
{
    memset(s_res, 0, sizeof(s_res));
}

void results_set(test_id_t id, test_status_t st, uint32_t t_ms, const char *reason_fmt, ...)
{
    if (id >= T_COUNT) return;
    s_res[id].st = st;
    s_res[id].t_ms = t_ms;
    s_res[id].reason[0] = '\0';
    if (reason_fmt) {
        va_list ap;
        va_start(ap, reason_fmt);
        vsnprintf(s_res[id].reason, sizeof(s_res[id].reason), reason_fmt, ap);
        va_end(ap);
        utf8_trim_partial(s_res[id].reason); /* a cut never splits a letter */
    }
}

void results_detail(test_id_t id, const char *fmt, ...)
{
    if (id >= T_COUNT) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_res[id].detail, sizeof(s_res[id].detail), fmt, ap);
    va_end(ap);
    utf8_trim_partial(s_res[id].detail);
}

void results_abandon(test_id_t id, uint32_t t_ms, const char *why)
{
    if (id < T_COUNT && s_res[id].st == TS_RUNNING) {
        results_set(id, TS_NOT_RUN, t_ms, "%s", why);
    }
}

const test_result_t *results_get(test_id_t id)
{
    return (id < T_COUNT) ? &s_res[id] : NULL;
}

void results_counts(int *pass, int *fail, int *blocked, int *not_run)
{
    *pass = *fail = *blocked = *not_run = 0;
    for (int i = 0; i < T_COUNT; i++) {
        switch (s_res[i].st) {
        case TS_PASS: (*pass)++; break;
        case TS_FAIL: (*fail)++; break;
        case TS_BLOCKED:
        case TS_SKIPPED: (*blocked)++; break;
        default: (*not_run)++; break;
        }
    }
}
