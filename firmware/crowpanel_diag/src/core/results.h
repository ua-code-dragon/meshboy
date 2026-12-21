#ifndef RESULTS_H
#define RESULTS_H
/* Session test-result registry. Statuses follow task T01 section 4:
 * NOT RUN, RUNNING, PASS, FAIL, BLOCKED (with reason), SKIPPED (optional HW). */
#include <stdint.h>

typedef enum {
    TS_NOT_RUN = 0,
    TS_RUNNING,
    TS_PASS,
    TS_FAIL,
    TS_BLOCKED,
    TS_SKIPPED,
} test_status_t;

typedef enum {
    T_DISPLAY = 0,
    T_DISPLAY_SPEED,
    T_BACKLIGHT,
    T_BUZZER,
    T_TOUCH_CAL,
    T_TOUCH_VERIFY,
    T_TOUCH_TRACE,
    T_KEYBOARD,
    T_SD,
    T_DIGITAL_BTN,
    T_ADKEY_CAL,
    T_ADKEY_VALID,
    T_ADKEY_INTERF,
    T_ADKEY_REPEAT,
    T_RESET,
    T_SOAK,
    T_COUNT
} test_id_t;

typedef struct {
    test_status_t st;
    uint32_t t_ms;        /* uptime when last updated */
    char reason[96];      /* short reason / blocker; UTF-8, room for Cyrillic */
    char detail[192];     /* measurements, operator confirmations */
} test_result_t;

/* English names for the reports and the USB console */
const char *results_status_name(test_status_t s);
/* the status in the language of the screen (lang/lang.h) */
const char *results_status_text(test_status_t s);
/* English test names for the reports and the USB console */
const char *results_test_name(test_id_t id);
/* the test name in the language of the screen */
const char *results_test_text(test_id_t id);
void results_init(void);
void results_set(test_id_t id, test_status_t st, uint32_t t_ms, const char *reason_fmt, ...)
    __attribute__((format(printf, 4, 5)));
void results_detail(test_id_t id, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
const test_result_t *results_get(test_id_t id);
/* RUNNING -> NOT RUN with a reason (operator left before finishing). */
void results_abandon(test_id_t id, uint32_t t_ms, const char *why);
void results_counts(int *pass, int *fail, int *blocked, int *not_run);
#endif
