/* Main loop, SD state and USB commands. Follows crowpanel_diag/src/ui/app.c,
 * whose interface (ui/app.h) the shared test pages use. */
#include "ui/app.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "build_info.h"
#include "config.h"
#include "core/results.h"
#include "core/sdcheck.h"
#include "core/utf8.h"
#include "hal/boot_guard.h"
#include "hal/fs.h"
#include "hal/outputs.h"
#include "hal/persist.h"
#include "hal/sd_spi.h"
#include "hal/sysinfo.h"
#include "hardware/watchdog.h"
#include "lang/mb_lang.h"
#include "ui/page_adkey.h"
#include "ui/page_touch.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "report.h"
#include "ui/screensaver.h"
#include "ui/touch_input.h"
#include "commands.h"
#include "mb.h"

static loop_stats_t s_loop;
static app_sd_state_t s_sd = SDS_UNKNOWN;
static char s_sd_err[64] = "not probed";
static char s_sd_err_ui[160] = TXT_APP_SD_ERR_NOT_PROBED; /* the same for the screen */
static char s_session[24];
static char s_kbd[CFG_KBD_MAX_BYTES + 1];
static int s_kbd_mismatch = -2; /* -2 = not run */
static char s_notes[512];
static char s_cmd[200];
static unsigned s_cmd_len;

uint32_t app_uptime_ms(void)
{
    return to_ms_since_boot(get_absolute_time());
}

const char *app_build_id(void)
{
    return BUILD_ID;
}

const loop_stats_t *app_loop_stats(void)
{
    return &s_loop;
}

void app_loop_stats_reset_max(void)
{
    s_loop.max_loop_us = 0;
}

app_sd_state_t app_sd_state(void)
{
    return s_sd;
}

const char *app_sd_state_str(void)
{
    switch (s_sd) {
    case SDS_NO_CARD: return "NO CARD";
    case SDS_MOUNTED: return "MOUNTED";
    case SDS_ERROR: return "ERROR";
    default: return "NOT PROBED";
    }
}

const char *app_sd_state_text(void)
{
    switch (s_sd) {
    case SDS_NO_CARD: return TXT_APP_SD_NO_CARD;
    case SDS_MOUNTED: return TXT_APP_SD_MOUNTED;
    case SDS_ERROR: return TXT_APP_SD_ERROR;
    default: return TXT_APP_SD_NOT_PROBED;
    }
}

const char *app_sd_last_error(void)
{
    return s_sd_err;
}

const char *app_sd_last_error_text(void)
{
    return s_sd_err_ui;
}

/* the operation app_sd_error() gets in English, as the screen names it */
static void op_text(char *out, size_t cap, const char *where)
{
    static const struct {
        const char *name, *text;
    } k[] = {
        {"mount", TXT_APP_OP_MOUNT},        {"mkdir session", TXT_APP_OP_MKDIR_SESSION},
        {"mkdir", TXT_APP_OP_MKDIR},        {"getfree", TXT_APP_OP_GETFREE},
        {"open", TXT_RES_OP_OPEN},          {"write", TXT_RES_OP_WRITE},
        {"close", TXT_RES_OP_CLOSE},        {"session dir", TXT_RES_OP_SESSION_DIR},
    };
    for (unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        if (strcmp(where, k[i].name) == 0) {
            snprintf(out, cap, "%s", k[i].text);
            return;
        }
    }
    for (int st = SDC_IDLE; st <= SDC_CANCELLED; st++) { /* the SD test stages */
        if (strcmp(where, sdc_stage_name((sdc_stage_t)st)) == 0) {
            snprintf(out, cap, "%s", sdc_stage_text((sdc_stage_t)st));
            return;
        }
    }
    if (strncmp(where, "mkdir ", 6) == 0) {
        snprintf(out, cap, TXT_APP_OP_MKDIR_PATH, where + 6);
    } else {
        snprintf(out, cap, "%s", where);
    }
}

void app_sd_error(int rc, const char *where)
{
    snprintf(s_sd_err, sizeof(s_sd_err), "%s: %s (%d), card: %s", where, fs_err_name(rc), rc,
             sd_err_name(sd_last_error()));
    /* the FatFs error name stays (a code) */
    char op[48];
    op_text(op, sizeof(op), where);
    snprintf(s_sd_err_ui, sizeof(s_sd_err_ui), TXT_APP_SD_ERR_FMT, op, fs_err_name(rc), rc,
             sd_err_text(sd_last_error()));
    utf8_trim_partial(s_sd_err_ui);
    s_sd = SDS_ERROR;
}

int app_sd_mount(void)
{
    if (fs_mounted()) {
        s_sd = SDS_MOUNTED;
        return 0;
    }
    int rc = fs_mount();
    if (rc == 0) {
        s_sd = SDS_MOUNTED;
        snprintf(s_sd_err, sizeof(s_sd_err), "none");
        snprintf(s_sd_err_ui, sizeof(s_sd_err_ui), "%s", TXT_APP_SD_ERR_NONE);
        return 0;
    }
    if (sd_last_error() == SD_ERR_NO_RESPONSE && !sd_ready()) {
        s_sd = SDS_NO_CARD;
        snprintf(s_sd_err, sizeof(s_sd_err), "no card detected (CMD0 no response)");
        snprintf(s_sd_err_ui, sizeof(s_sd_err_ui), "%s", TXT_APP_SD_ERR_NO_CARD);
        results_set(T_SD, TS_BLOCKED, app_uptime_ms(), "%s", TXT_APP_SD_NO_CARD);
    } else {
        app_sd_error(rc, "mount");
    }
    return rc ? rc : -1;
}

void app_sd_unmount(void)
{
    fs_unmount();
    sd_deinit();
    s_sd = SDS_UNKNOWN;
    s_session[0] = '\0';
}

int app_session_dir(char *out, unsigned cap)
{
    if (s_sd != SDS_MOUNTED) {
        return -1;
    }
    int rc = fs_mkdir_p(CFG_SD_DIR);
    if (rc) {
        app_sd_error(rc, "mkdir " CFG_SD_DIR);
        return rc;
    }
    if (s_session[0] == '\0' || !fs_exists(s_session)) {
        char p[24];
        for (int i = 1; i < 10000; i++) {
            snprintf(p, sizeof(p), CFG_SD_DIR "/S%04d", i);
            if (!fs_exists(p)) {
                rc = fs_mkdir_p(p);
                if (rc) {
                    app_sd_error(rc, "mkdir session");
                    return rc;
                }
                snprintf(s_session, sizeof(s_session), "%s", p);
                break;
            }
        }
    }
    if (s_session[0] == '\0') {
        return -2;
    }
    snprintf(out, cap, "%s", s_session);
    return 0;
}

void app_set_keyboard_result(const char *text, int mismatch_idx, bool confirmed)
{
    (void)confirmed;
    strncpy(s_kbd, text, sizeof(s_kbd) - 1);
    s_kbd[sizeof(s_kbd) - 1] = '\0';
    s_kbd_mismatch = mismatch_idx;
}

const char *app_keyboard_text(void) { return s_kbd; }
int app_keyboard_mismatch(void) { return s_kbd_mismatch; }

void app_note(const char *fmt, ...)
{
    size_t len = strlen(s_notes);
    if (len + 2 >= sizeof(s_notes)) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_notes + len, sizeof(s_notes) - len - 1, fmt, ap);
    va_end(ap);
    len = strlen(s_notes);
    if (len + 1 < sizeof(s_notes)) {
        s_notes[len] = '\n';
        s_notes[len + 1] = '\0';
    }
}

const char *app_notes(void)
{
    return s_notes;
}

void app_request_touch_recal(void)
{
    page_touch_start_calibration();
}

/* ---- USB / UART text commands (optional; never required for the UI) ---- */
static void cmd_exec(const char *c)
{
    if (strcmp(c, "help") == 0) {
        printf("commands: help status results report touch-cal touch-erase adk-erase "
               "reboot bootsel\n");
        commands_help();
    } else if (strcmp(c, "status") == 0 || strcmp(c, "results") == 0 ||
               strcmp(c, "report") == 0) {
        report_print_stdout(strcmp(c, "report") == 0);
    } else if (strcmp(c, "touch-cal") == 0) {
        printf("starting touch calibration on screen\n");
        app_request_touch_recal();
    } else if (strcmp(c, "touch-erase") == 0) {
        printf("touch calibration erased: %d\n", tin_erase_cal());
    } else if (strcmp(c, "adk-erase") == 0) {
        printf("AD KEY calibration erased: %d\n", adk_rt_erase_saved());
    } else if (strcmp(c, "reboot") == 0) {
        printf("rebooting\n");
        sleep_ms(50);
        guard_planned();
        watchdog_reboot(0, 0, 10);
        for (;;) tight_loop_contents();
    } else if (strcmp(c, "bootsel") == 0) {
        printf("rebooting to BOOTSEL (UF2 drive)\n");
        sleep_ms(50);
        guard_planned();
        reset_usb_boot(0, 0);
    } else if (c[0] && !commands_exec(c)) {
        printf("unknown command '%s' (try help)\n", c);
    }
}

static void cmd_poll(uint64_t now)
{
    for (int i = 0; i < 16; i++) {
        int ch = getchar_timeout_us(0);
        if (ch == PICO_ERROR_TIMEOUT || ch < 0) {
            return;
        }
        saver_activity(now); /* serial input counts as activity */
        if (ch == '\r' || ch == '\n') {
            s_cmd[s_cmd_len] = '\0';
            cmd_exec(s_cmd);
            s_cmd_len = 0;
        } else if (s_cmd_len + 1 < sizeof(s_cmd)) {
            s_cmd[s_cmd_len++] = (char)ch;
        }
    }
}

void app_step(uint64_t now)
{
    static uint64_t prev;
    if (!prev) prev = now;
    watchdog_update();
    touch_ev_t ev;
    if ((commands_touch(now, &ev) || tin_poll(now, &ev)) && !saver_filter_touch(&ev, now)) {
        ui_dispatch_touch(&ev);
    }
    adk_rt_service(now);
    mb_service(now);
    if (!saver_service(now)) {
        ui_tick(now);
    }
    buzzer_service();
    cmd_poll(now);
    uint64_t end = time_us_64();
    uint32_t dt = (uint32_t)(end - prev);
    prev = end;
    s_loop.loops++;
    s_loop.last_loop_us = dt;
    if (dt > s_loop.max_loop_us) s_loop.max_loop_us = dt;
    if (dt > s_loop.max_loop_us_ever) s_loop.max_loop_us_ever = dt;
}

void app_run(void)
{
    for (;;) {
        app_step(time_us_64());
    }
}
