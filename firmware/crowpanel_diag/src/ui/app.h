#ifndef APP_H
#define APP_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { SDS_UNKNOWN = 0, SDS_NO_CARD, SDS_MOUNTED, SDS_ERROR } app_sd_state_t;

typedef struct {
    uint32_t loops;
    uint32_t last_loop_us;
    uint32_t max_loop_us;      /* since last reset */
    uint32_t max_loop_us_ever;
    uint64_t max_reset_t;
} loop_stats_t;

uint32_t app_uptime_ms(void);
const char *app_build_id(void);
const loop_stats_t *app_loop_stats(void);
void app_loop_stats_reset_max(void);

/* SD state shared by all pages (no card-detect: state comes from commands) */
app_sd_state_t app_sd_state(void);
/* English for the reports and the USB console ... */
const char *app_sd_state_str(void);
const char *app_sd_last_error(void);
/* ... and the same in the language of the screen (lang/lang.h) */
const char *app_sd_state_text(void);
const char *app_sd_last_error_text(void);
int app_sd_mount(void);         /* init + mount; updates state and the SD result */
void app_sd_unmount(void);
/* where: the operation (English, a FatFs/SD term); sets both error texts */
void app_sd_error(int rc, const char *where);
/* Session export directory /PBDIAG/Snnnn, created on first use. */
int app_session_dir(char *out, unsigned cap);

/* Keyboard test outcome for reports */
void app_set_keyboard_result(const char *text, int mismatch_idx, bool confirmed);
const char *app_keyboard_text(void);
int app_keyboard_mismatch(void);

/* Display judgement details for reports */
void app_note(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
const char *app_notes(void);

void app_step(uint64_t now_us); /* one main-loop iteration (also used by the simulator) */
void app_run(void) __attribute__((noreturn));
void app_request_touch_recal(void);
#endif
