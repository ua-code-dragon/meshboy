/* Results matrix (on-screen, no card needed) and chunked SD export into a
 * fresh session directory /PBDIAG/Snnnn (create-new: never overwrites). */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "board.h"
#include "config.h"
#include "core/utf8.h"
#include "hal/fs.h"
#include "lang/lang.h"
#include "report.h"
#include "pico/stdlib.h"
#include "ui.h"

enum { V_LIST, V_DETAIL, V_EXPORT };
static int s_view, s_detail_page;
static rpt_cursor_t s_cur;
static int s_kind;
static bool s_exporting;
static char s_dir[24];
static char s_chunk[1024];
static uint32_t s_bytes[RPT_COUNT];
static char s_msg[192]; /* UTF-8: 2 bytes a Cyrillic letter */
static uint16_t s_msg_c;

enum { B_DETAIL, B_EXPORT, B_USB, B_PREV, B_NEXT, B_DONE };
static const ui_btn_t k_list_btns[] = {
    {{4, 284, 150, 34}, TXT_RES_DETAILS, B_DETAIL},
    {{158, 284, 170, 34}, TXT_RES_EXPORT, B_EXPORT},
    {{332, 284, 144, 34}, TXT_RES_USB, B_USB},
};
static const ui_btn_t k_detail_btns[] = {
    {{4, 284, 150, 34}, TXT_RES_PREV, B_PREV},
    {{158, 284, 150, 34}, TXT_RES_NEXT, B_NEXT},
    {{332, 284, 144, 34}, TXT_RES_TO_LIST, B_DONE},
};
static const ui_btn_t k_done_btn[] = {{{332, 284, 144, 34}, TXT_RES_DONE, B_DONE}};

static const char k_ell[] = "\xE2\x80\xA6"; /* U+2026 */

/* Copies into out (cap bytes) the whole letters of s that fit in room px;
 * without wrap it keeps room for a "..." after them, with wrap it breaks
 * between two words where it can. Returns where the rest of s starts. */
static const char *take(char *out, size_t cap, const char *s, int room, bool wrap)
{
    size_t len = strlen(s), i = 0, space = 0;
    if (!wrap) room -= gfx_text_width(k_ell, 1);
    int w = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) n = 1;
        char g[5] = {0};
        memcpy(g, s + i, (size_t)n);
        w += gfx_text_width(g, 1);
        if (w > room || i + (size_t)n + sizeof(k_ell) > cap) break;
        if (s[i] == ' ') space = i;
        i += (size_t)n;
    }
    if (wrap && i < len && space > 0 && s[i] != ' ') i = space; /* break between words */
    size_t end = i;
    while (end > 0 && s[end - 1] == ' ') end--;
    memcpy(out, s, end);
    out[end] = '\0';
    while (s[i] == ' ') i++;
    return s + i;
}

/* s as it fits in room px: if too wide, the whole letters that fit and "..." */
static const char *fit(char *out, size_t cap, const char *s, int room)
{
    if (gfx_text_width(s, 1) <= room) return s;
    take(out, cap, s, room, false);
    strcat(out, k_ell);
    return out;
}

/* The list: test | status | reason. A status wider than its 72 px column
 * (Ukrainian) takes the room from the test names as far as they allow, then
 * from the reasons; texts keep 6 px apart. */
#define LIST_NAME_W 176
#define LIST_ST_W 72
static void draw_list(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_RES_TITLE, true);
    int st_w = LIST_ST_W, names = 0;
    for (int s = TS_NOT_RUN; s <= TS_SKIPPED; s++) {
        int w = gfx_text_width(results_status_text((test_status_t)s), 1) + 6;
        if (w > st_w) st_w = w;
    }
    for (int i = 0; i < T_COUNT; i++) {
        int w = gfx_text_width(results_test_text((test_id_t)i), 1) + 6;
        if (w > names) names = w;
    }
    int name_w = LIST_NAME_W - (st_w - LIST_ST_W);
    if (name_w < names) name_w = names;
    int st_x = 2 + name_w + 2, rs_x = st_x + st_w + 2, rs_w = LCD_W - 2 - rs_x;
    for (int i = 0; i < T_COUNT; i++) {
        const test_result_t *r = results_get((test_id_t)i);
        int y = 33 + i * 15;
        char why[sizeof(r->reason) + 4];
        gfx_text(2, y, results_test_text((test_id_t)i), C_FG, C_BG, 1, name_w);
        gfx_text(st_x, y, results_status_text(r->st), ui_status_color(r->st), C_BG, 1, st_w);
        gfx_text(rs_x, y, fit(why, sizeof(why), r->reason, rs_w), C_DIM, C_BG, 1, rs_w);
    }
    ui_draw_btns(k_list_btns, 3);
}

#define DETAIL_PER_PAGE 4
#define DETAIL_W 466
static void draw_detail(void)
{
    lcd_fill_screen(C_BG);
    ui_header(TXT_RES_TITLE_DETAILS, true);
    for (int k = 0; k < DETAIL_PER_PAGE; k++) {
        int i = s_detail_page * DETAIL_PER_PAGE + k;
        if (i >= T_COUNT) break;
        const test_result_t *r = results_get((test_id_t)i);
        int y = 34 + k * 62;
        gfx_textf(2, y, ui_status_color(r->st), C_BG, 1, 476, TXT_RES_DETAIL_HEAD,
                  results_test_text((test_id_t)i), results_status_text(r->st),
                  (unsigned long)(r->t_ms / 1000u));
        char line[sizeof(r->detail) + 4];
        gfx_text(10, y + 16, fit(line, sizeof(line), r->reason[0] ? r->reason : "-", DETAIL_W),
                 C_FG, C_BG, 1, DETAIL_W);
        /* the detail on two lines, broken between words, never inside a letter */
        const char *rest = take(line, sizeof(line), r->detail, DETAIL_W, true);
        gfx_text(10, y + 32, line, C_DIM, C_BG, 1, DETAIL_W);
        char line2[sizeof(r->detail) + 4];
        gfx_text(10, y + 46, fit(line2, sizeof(line2), rest, DETAIL_W), C_DIM, C_BG, 1, DETAIL_W);
    }
    ui_draw_btns(k_detail_btns, 3);
}

static void export_draw(void)
{
    for (int k = 0; k < RPT_COUNT; k++) {
        bool cur = s_exporting && k == s_kind;
        gfx_textf(10, 80 + k * 20, cur ? C_ACCENT : (k < s_kind || !s_exporting) && s_bytes[k] ? C_GREEN : C_DIM,
                  C_BG, 1, 460, TXT_RES_EXPORT_ROW, report_filename((rpt_kind_t)k),
                  (unsigned long)s_bytes[k], cur ? TXT_RES_WRITING : "");
    }
    char m[sizeof(s_msg) + 4];
    gfx_text(10, 190, fit(m, sizeof(m), s_msg, 460), s_msg_c, C_BG, 1, 460);
}

/* what: the operation in English for the SD error (reports), what_text: on the screen */
static void export_fail(const char *what, const char *what_text, int rc)
{
    fs_close(0);
    s_exporting = false;
    snprintf(s_msg, sizeof(s_msg), TXT_RES_FAILED, what_text, fs_err_name(rc));
    s_msg_c = C_RED;
    app_sd_error(rc, what);
}

static void open_current(void)
{
    char path[64];
    snprintf(path, sizeof(path), "%s/%s", s_dir, report_filename((rpt_kind_t)s_kind));
    int rc = fs_open(0, path, "wx");
    if (rc) {
        export_fail("open", TXT_RES_OP_OPEN, rc);
        return;
    }
    report_begin(&s_cur, (rpt_kind_t)s_kind);
}

static void export_start(void)
{
    s_view = V_EXPORT;
    lcd_fill_screen(C_BG);
    ui_header(TXT_RES_TITLE_EXPORT, true);
    memset(s_bytes, 0, sizeof(s_bytes));
    s_msg[0] = '\0';
    if (app_sd_state() != SDS_MOUNTED) {
        app_sd_mount();
    }
    if (app_sd_state() != SDS_MOUNTED) {
        snprintf(s_msg, sizeof(s_msg), TXT_RES_NO_CARD, app_sd_state_text());
        s_msg_c = C_ORANGE;
        export_draw();
        ui_draw_btns(k_done_btn, 1);
        return;
    }
    int rc = app_session_dir(s_dir, sizeof(s_dir));
    if (rc) {
        export_fail("session dir", TXT_RES_OP_SESSION_DIR, rc);
        export_draw();
        ui_draw_btns(k_done_btn, 1);
        return;
    }
    gfx_textf(10, 44, C_FG, C_BG, 1, 460, TXT_RES_DIR, s_dir);
    s_kind = 0;
    s_exporting = true;
    open_current();
    snprintf(s_msg, sizeof(s_msg), "%s", TXT_RES_WRITING_MSG);
    s_msg_c = C_DIM;
    export_draw();
    ui_draw_btns(k_done_btn, 1);
}

static void export_step(void)
{
    size_t n = report_next(&s_cur, s_chunk, sizeof(s_chunk));
    if (n) {
        uint32_t w = 0;
        int rc = fs_write(0, s_chunk, (uint32_t)n, &w);
        if (rc || w != n) {
            export_fail("write", TXT_RES_OP_WRITE, rc ? rc : -2);
            export_draw();
            return;
        }
        s_bytes[s_kind] += (uint32_t)n;
        return;
    }
    int rc = fs_sync(0);
    if (rc == 0) rc = fs_close(0);
    else fs_close(0);
    if (rc) {
        export_fail("close", TXT_RES_OP_CLOSE, rc);
        export_draw();
        return;
    }
    if (++s_kind >= RPT_COUNT) {
        s_exporting = false;
        snprintf(s_msg, sizeof(s_msg), TXT_RES_COMPLETE, s_dir);
        s_msg_c = C_GREEN;
        app_note("export %s complete", s_dir);
    } else {
        open_current();
    }
    export_draw();
}

static void enter(void)
{
    s_view = V_LIST;
    draw_list();
}

static void leave(void)
{
    if (s_exporting) {
        fs_close(0);
        s_exporting = false;
    }
}

static uint64_t s_next_draw;

static void tick(uint64_t now)
{
    ui_header_clock(now);
    if (s_view == V_EXPORT && s_exporting) {
        export_step();
        if (now >= s_next_draw) {
            s_next_draw = now + 200000u;
            export_draw();
        }
    }
}

static void touch(const touch_ev_t *ev)
{
    bool back = ui_back_pressed(ev);
    int id;
    switch (s_view) {
    case V_LIST:
        if (back) {
            ui_goto(&page_menu);
            return;
        }
        id = ui_btn_event(k_list_btns, 3, ev);
        if (id == B_DETAIL) {
            s_view = V_DETAIL;
            s_detail_page = 0;
            draw_detail();
        } else if (id == B_EXPORT) {
            export_start();
        } else if (id == B_USB) {
            report_print_stdout(true);
            ui_footer(TXT_RES_PRINTED, C_DIM);
        }
        return;
    case V_DETAIL:
        id = ui_btn_event(k_detail_btns, 3, ev);
        if (back || id == B_DONE) {
            enter();
        } else if (id == B_PREV && s_detail_page > 0) {
            s_detail_page--;
            draw_detail();
        } else if (id == B_NEXT && (s_detail_page + 1) * DETAIL_PER_PAGE < T_COUNT) {
            s_detail_page++;
            draw_detail();
        }
        return;
    case V_EXPORT:
        id = ui_btn_event(k_done_btn, 1, ev);
        if (back || id == B_DONE) {
            if (s_exporting) {
                leave();
                snprintf(s_msg, sizeof(s_msg), "%s", TXT_RES_CANCELLED);
            }
            enter();
        }
        return;
    }
}

const page_t page_results = {"results", enter, leave, tick, touch};
