/*
 * Non-destructive SD integrity test. Never formats, never overwrites: test
 * files are created with "create new" semantics in /PBDIAG and named
 * T0001.BIN, T0002.BIN ... (first free name). Cleanup deletes only files that
 * match that name pattern AND carry this firmware's header magic.
 */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "core/sdcheck.h"
#include "hal/fs.h"
#include "hal/sd_spi.h"
#include <stdint.h>
#include "lang/lang.h"
#include "pico/stdlib.h"
#include "sd_shared.h"
#include "ui.h"

static sdc_job_t s_job;
static uint8_t s_buf[CFG_SD_CHUNK], s_exp[CFG_SD_CHUNK];
static fs_info_t s_info;
static int s_info_rc = -1;
static uint32_t s_size_kib = CFG_SD_DEFAULT_KIB;
static bool s_has_job;
static uint64_t s_next_draw;
static char s_msg[192]; /* UTF-8: 2 bytes a Cyrillic letter */
static uint16_t s_msg_color = C_DIM;

/* ---- sdc_io_t adapter onto the FatFs wrapper (ctx = handle) ---- */
#define H(c) ((int)(intptr_t)(c))
static int io_open_new(void *c, const char *p) { return fs_open(H(c), p, "wx"); }
static int io_open_read(void *c, const char *p) { return fs_open(H(c), p, "r"); }
static int io_write(void *c, const void *b, uint32_t n, uint32_t *w) { return fs_write(H(c), b, n, w); }
static int io_read(void *c, void *b, uint32_t n, uint32_t *g) { return fs_read(H(c), b, n, g); }
static int io_sync(void *c) { return fs_sync(H(c)); }
static int io_close(void *c) { return fs_close(H(c)); }
static int io_remount(void *c) { (void)c; return fs_remount(); }
static int io_size(void *c, uint32_t *s) { return fs_size(H(c), s); }

void sd_io_for_handle(sdc_io_t *io, int h)
{
    *io = (sdc_io_t){io_open_new, io_open_read, io_write, io_read, io_sync,
                     io_close,    io_remount,   io_size,  (void *)(intptr_t)h};
}

int sd_new_test_path(char *path, size_t cap)
{
    int rc = fs_mkdir_p(CFG_SD_DIR);
    if (rc) return rc;
    for (int i = 1; i < 10000; i++) {
        snprintf(path, cap, CFG_SD_DIR "/T%04d.BIN", i);
        if (!fs_exists(path)) return 0;
    }
    path[0] = '\0';
    return -1;
}

enum { B_MOUNT, B_RUN, B_CANCEL, B_CLEAN, B_UNMOUNT, B_S16, B_S64, B_S256, B_S1024 };
static const ui_btn_t k_btns[] = {
    {{4, 34, 114, 40}, TXT_SD_MOUNT, B_MOUNT},
    {{122, 34, 114, 40}, TXT_SD_RUN, B_RUN},
    {{240, 34, 114, 40}, TXT_SD_CANCEL, B_CANCEL},
    {{358, 34, 118, 40}, TXT_SD_CLEANUP, B_CLEAN},
    {{4, 78, 114, 34}, TXT_SD_UNMOUNT, B_UNMOUNT},
    {{170, 78, 74, 34}, TXT_SD_16K, B_S16},
    {{248, 78, 74, 34}, TXT_SD_64K, B_S64},
    {{326, 78, 74, 34}, TXT_SD_256K, B_S256},
    {{404, 78, 72, 34}, TXT_SD_1M, B_S1024},
};
/* message line, between the test job lines and the footer */
#define MSG_Y 282
#define MSG_W 472
#define NBTN (int)(sizeof(k_btns) / sizeof(k_btns[0]))

static void msg(uint16_t c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void msg(uint16_t c, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_msg, sizeof(s_msg), fmt, ap);
    va_end(ap);
    s_msg_color = c;
}

static void draw_info(void)
{
    int y = 120;
    /* the screen's own state texts: app_sd_state_str() and app_sd_last_error()
     * stay English for the reports */
    const char *st = TXT_SD_ST_UNKNOWN, *info = TXT_SD_INFO_UNKNOWN;
    switch (app_sd_state()) {
    case SDS_MOUNTED: st = TXT_SD_ST_MOUNTED; info = sd_type_name(sd_type()); break;
    case SDS_NO_CARD: st = TXT_SD_ST_NO_CARD; info = TXT_SD_INFO_NO_CARD; break;
    case SDS_ERROR: st = TXT_SD_ST_ERROR; info = app_sd_last_error_text(); break;
    default: break;
    }
    gfx_textf(6, y, app_sd_state() == SDS_MOUNTED ? C_GREEN : C_ACCENT, C_BG, 1, 468,
              TXT_SD_CARD, st, info);
    if (app_sd_state() == SDS_MOUNTED && s_info_rc == 0) {
        gfx_textf(6, y + 18, C_FG, C_BG, 1, 468, TXT_SD_FS_INFO,
                  fs_type_name(s_info.fs_type), (unsigned long)(s_info.total_kib / 1024u),
                  (unsigned long)(s_info.free_kib / 1024u), s_info.label);
    } else {
        gfx_text(6, y + 18, "", C_FG, C_BG, 1, 468);
    }
    gfx_textf(6, y + 36, C_DIM, C_BG, 1, 468, TXT_SD_WORKLOAD,
              (unsigned long)s_size_kib, CFG_SD_CHUNK, CFG_SD_DIR);
}

/* Job lines from y=180: progress bar, status, written, read, CRC, failure;
 * written and read have a line each (together they need ~76 columns). */
static void draw_job(void)
{
    int y = 180;
    if (!s_has_job) {
        gfx_text(6, y, TXT_SD_NO_RUN, C_DIM, C_BG, 1, 468);
        lcd_fill_rect(6, y + 16, 468, MSG_Y - 2 - (y + 16), C_BG);
    } else {
        sdc_job_t *j = &s_job;
        uint32_t pct = (uint32_t)(((uint64_t)(j->written + j->verified) * 100u) / (2u * j->total));
        lcd_fill_rect(6, y, (int)(468 * pct / 100u), 8, C_FG);
        lcd_fill_rect(6 + (int)(468 * pct / 100u), y, 468 - (int)(468 * pct / 100u), 8, C_PANEL);
        gfx_textf(6, y + 12, C_FG, C_BG, 1, 468, TXT_SD_JOB,
                  sdc_busy(j) ? TXT_ST_RUNNING : sdc_passed(j) ? TXT_ST_PASS : TXT_SD_STOPPED,
                  sdc_stage_text(j->stage), j->path);
        float wt = j->t_write_end_us > j->t_start_us ? (j->t_write_end_us - j->t_start_us) / 1e6f : 0;
        float rt = (j->t_end_us > j->t_read_start_us && j->stage == SDC_DONE)
                       ? (j->t_end_us - j->t_read_start_us) / 1e6f
                       : 0;
        gfx_textf(6, y + 30, C_FG, C_BG, 1, 468, TXT_SD_WRITTEN, (unsigned long)j->written,
                  (double)wt, (double)(wt > 0 ? j->written / 1024.0f / wt : 0));
        gfx_textf(6, y + 48, C_FG, C_BG, 1, 468, TXT_SD_READ, (unsigned long)j->verified,
                  (double)rt, (double)(rt > 0 ? j->verified / 1024.0f / rt : 0));
        gfx_textf(6, y + 66, C_FG, C_BG, 1, 468, TXT_SD_CRC,
                  (unsigned long)j->crc_write, (unsigned long)j->crc_read,
                  (unsigned long)j->size_reported);
        if (j->stage == SDC_FAILED) {
            if (j->mismatch) {
                gfx_textf(6, y + 84, C_RED, C_BG, 1, 468, TXT_SD_FAILED_BYTE,
                          sdc_stage_text(j->failed_stage), (unsigned long)j->mismatch_offset,
                          j->mismatch_expected, j->mismatch_got);
            } else {
                gfx_textf(6, y + 84, C_RED, C_BG, 1, 468, TXT_SD_FAILED_ERR,
                          sdc_stage_text(j->failed_stage), j->err,
                          j->err > 0 ? fs_err_name(j->err) : TXT_SD_INTEGRITY);
            }
        } else {
            gfx_text(6, y + 84, j->stage == SDC_CANCELLED ? TXT_SD_CANCELLED : "",
                     C_ACCENT, C_BG, 1, 468);
        }
    }
    gfx_text(6, MSG_Y, s_msg, s_msg_color, C_BG, 1, MSG_W);
    ui_footer(TXT_SD_FOOTER, C_DIM);
}

static void draw(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_SD_TITLE, true);
    ui_draw_btns(k_btns, NBTN);
    draw_info();
    draw_job();
}

static void do_mount(void)
{
    msg(C_DIM, "%s", TXT_SD_PROBING);
    gfx_text(6, MSG_Y, s_msg, s_msg_color, C_BG, 1, MSG_W);
    int rc = app_sd_mount();
    if (rc == 0) {
        gfx_text(6, MSG_Y, TXT_SD_READING_FREE, C_DIM, C_BG, 1, MSG_W);
        s_info_rc = fs_info(&s_info);
        if (s_info_rc) {
            app_sd_error(s_info_rc, "getfree");
            msg(C_RED, TXT_SD_FREE_FAILED, fs_err_name(s_info_rc));
        } else {
            msg(C_GREEN, "%s", TXT_SD_MOUNTED_OK);
        }
    } else if (app_sd_state() == SDS_NO_CARD) {
        msg(C_ACCENT, "%s", TXT_SD_BLOCKED);
    } else {
        msg(C_RED, TXT_SD_MOUNT_FAILED, app_sd_last_error_text());
    }
}

static void start_test(void)
{
    if (app_sd_state() != SDS_MOUNTED) {
        do_mount();
        if (app_sd_state() != SDS_MOUNTED) {
            draw();
            return;
        }
    }
    if (s_info_rc == 0 && s_info.free_kib < s_size_kib + CFG_SD_MIN_FREE_MARGIN_KIB) {
        msg(C_RED, TXT_SD_NO_SPACE, (unsigned long)s_info.free_kib);
        results_set(T_SD, TS_BLOCKED, app_uptime_ms(), TXT_SD_R_NO_SPACE);
        draw();
        return;
    }
    char path[32];
    int rc = sd_new_test_path(path, sizeof(path));
    if (rc) {
        if (rc > 0) app_sd_error(rc, "mkdir");
        msg(C_RED, TXT_SD_NO_FILE, CFG_SD_DIR, fs_err_name(rc));
        results_set(T_SD, TS_FAIL, app_uptime_ms(), TXT_SD_R_MKDIR, fs_err_name(rc));
        draw();
        return;
    }
    sdc_io_t io;
    sd_io_for_handle(&io, 0);
    sdc_begin(&s_job, &io, path, (uint32_t)time_us_64() ^ 0x5D1A6E5u, s_size_kib * 1024u,
              CFG_SD_CHUNK, s_buf, s_exp, time_us_64());
    s_has_job = true;
    results_set(T_SD, TS_RUNNING, app_uptime_ms(), TXT_SD_R_KIB, (unsigned long)s_size_kib);
    msg(C_DIM, "%s", TXT_SD_RUNNING);
    draw();
}

static void finish_job(void)
{
    sdc_job_t *j = &s_job;
    uint32_t t = app_uptime_ms();
    if (sdc_passed(j)) {
        float wt = (j->t_write_end_us - j->t_start_us) / 1e6f;
        float rt = (j->t_end_us - j->t_read_start_us) / 1e6f;
        results_set(T_SD, TS_PASS, t, TXT_SD_R_PASS, (unsigned long)j->total,
                    (unsigned long)j->crc_read);
        results_detail(T_SD, TXT_SD_D_PASS,
                       sd_type_name(sd_type()), fs_type_name(s_info.fs_type),
                       (double)(j->total / 1024.0f / wt), (double)(j->total / 1024.0f / rt),
                       j->path);
        msg(C_GREEN, "%s", TXT_SD_PASS);
    } else if (j->stage == SDC_CANCELLED) {
        results_set(T_SD, TS_NOT_RUN, t, TXT_SD_R_CANCELLED, sdc_stage_text(j->failed_stage));
        msg(C_ACCENT, TXT_SD_CANCEL_LEFT, j->path);
    } else {
        results_set(T_SD, TS_FAIL, t, TXT_SD_R_FAILED, sdc_stage_text(j->failed_stage), j->err);
        results_detail(T_SD, TXT_SD_D_FAILED, j->path, sd_err_text(sd_last_error()));
        if (j->err > 0) {
            app_sd_error(j->err, sdc_stage_name(j->failed_stage));
        }
        msg(C_RED, "%s", TXT_SD_FAIL);
    }
}

static void cleanup(void)
{
    if (app_sd_state() != SDS_MOUNTED) {
        msg(C_ACCENT, "%s", TXT_SD_MOUNT_FIRST);
        draw();
        return;
    }
    if (sdc_busy(&s_job)) {
        msg(C_ACCENT, "%s", TXT_SD_CANCEL_FIRST);
        draw();
        return;
    }
    /* collect candidates first (directory handle is separate from files) */
    char names[32][13];
    int n = 0;
    if (fs_opendir(CFG_SD_DIR) != 0) {
        msg(C_DIM, TXT_SD_NOTHING, CFG_SD_DIR);
        draw();
        return;
    }
    for (;;) {
        char nm[64];
        bool dir;
        uint32_t sz;
        if (fs_readdir(nm, sizeof(nm), &dir, &sz) != 0 || nm[0] == '\0') break;
        /* exact pattern T####.BIN (case as written by this firmware) */
        if (!dir && strlen(nm) == 9 && nm[0] == 'T' && strcmp(nm + 5, ".BIN") == 0 &&
            nm[1] >= '0' && nm[1] <= '9' && nm[2] >= '0' && nm[2] <= '9' && nm[3] >= '0' &&
            nm[3] <= '9' && nm[4] >= '0' && nm[4] <= '9' && n < 32) {
            strcpy(names[n++], nm);
        }
    }
    fs_closedir();
    int deleted = 0, skipped = 0;
    for (int i = 0; i < n; i++) {
        char path[32];
        snprintf(path, sizeof(path), CFG_SD_DIR "/%.12s", names[i]);
        uint8_t hdr[SDC_HEADER_LEN];
        uint32_t got = 0;
        bool ours = false;
        if (fs_open(1, path, "r") == 0) {
            ours = fs_read(1, hdr, sizeof(hdr), &got) == 0 && sdc_is_our_header(hdr, got);
            fs_close(1);
        }
        if (ours && fs_unlink(path) == 0) deleted++;
        else skipped++;
    }
    msg(C_GREEN, TXT_SD_CLEANED, deleted, skipped);
    if (fs_info(&s_info) == 0) s_info_rc = 0;
    draw();
}

static void enter(void)
{
    draw();
}

static void tick(uint64_t now)
{
    ui_header_clock(now);
    if (s_has_job && sdc_busy(&s_job)) {
        /* bounded work per loop: one chunk, keeps GUI and touch responsive */
        sdc_step(&s_job, time_us_64());
        if (!sdc_busy(&s_job)) {
            finish_job();
            draw_job();
            return;
        }
        if (now >= s_next_draw) {
            s_next_draw = now + 250000u;
            draw_job();
        }
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        if (sdc_busy(&s_job)) {
            sdc_cancel(&s_job, time_us_64());
            finish_job();
        }
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_btns, NBTN, ev);
    if (id < 0) return;
    if (sdc_busy(&s_job) && id != B_CANCEL) {
        msg(C_ACCENT, "%s", TXT_SD_BUSY);
        draw_job();
        return;
    }
    switch (id) {
    case B_MOUNT: do_mount(); draw(); break;
    case B_RUN: start_test(); break;
    case B_CANCEL:
        if (sdc_busy(&s_job)) {
            sdc_cancel(&s_job, time_us_64());
            finish_job();
        }
        draw();
        break;
    case B_CLEAN: cleanup(); break;
    case B_UNMOUNT:
        app_sd_unmount();
        s_info_rc = -1;
        msg(C_DIM, "%s", TXT_SD_UNMOUNTED);
        draw();
        break;
    case B_S16: s_size_kib = 16; draw_info(); break;
    case B_S64: s_size_kib = 64; draw_info(); break;
    case B_S256: s_size_kib = 256; draw_info(); break;
    case B_S1024: s_size_kib = 1024; draw_info(); break;
    }
}

const page_t page_sd = {"sd", enter, NULL, tick, touch};
