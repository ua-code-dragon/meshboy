/*
 * 11 RADIO LINK: state and counters of the UART to the ThinkNode, and the
 * loopback test of our own side (10 000 numbered blocks with a checksum). For
 * the test the ThinkNode wires are taken off and GP4 is wired to GP5.
 */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "core/crc32.h"
#include "config.h"
#include "hal/link_uart.h"
#include "lang/mb_lang.h"
#include "mb.h"

#define BLOCKS 10000u
#define BLEN 64

static bool s_test, s_internal;
static uint32_t s_sent, s_ok, s_bad, s_lost, s_t, s_t0, s_next_seq, s_last_rx;
static uint8_t s_rx[BLEN];
static int s_n;
static char s_result[64];       /* English, for the USB console */
static char s_result_txt[128];  /* the same on the screen; UTF-8 */
static uint16_t s_result_c;

enum { B_LOOP = 1, B_RECONNECT };
static char s_loop_label[48]; /* UTF-8: 2 bytes a Cyrillic letter */
static const ui_btn_t k_btns[] = {
    {{4, 280, 232, 36}, s_loop_label, B_LOOP},
    {{244, 280, 232, 36}, TXT_LINK_RECONNECT, B_RECONNECT},
};

static void draw_labels(void)
{
    snprintf(s_loop_label, sizeof(s_loop_label), "%s", s_test ? TXT_LINK_STOP : TXT_LINK_LOOP);
    ui_draw_btn(&k_btns[0], false);
}

static void draw_values(void)
{
    const mtc_t *m = &g_comm.mt;
    const link_stats_t *l = link_stats();
    const mtc_radio_t *r = &m->r;
    int y = 38;
    uint16_t c = mtc_ready(m) ? C_GREEN : C_ORANGE;
    gfx_textf(8, y, link_present() ? C_GREEN : C_ORANGE, C_BG, 1, 464, TXT_LINK_LINE,
              link_present() ? TXT_LINK_LINE_UP : TXT_LINK_LINE_DOWN);
    gfx_textf(8, y += 18, c, C_BG, 1, 464, TXT_LINK_STATE, mtc_state_text(m->st));
    if (m->syncs) {
        gfx_textf(8, y += 18, C_FG, C_BG, 1, 464, TXT_LINK_NODE, (unsigned long)r->node, r->long_name, r->fw);
        gfx_textf(8, y += 18, C_FG, C_BG, 1, 464, TXT_LINK_CHANNEL, r->ch_name,
                  mbs_label(mbs_regions, mbs_nregions, r->region),
                  r->preset ? mbs_label(mbs_presets, mbs_npresets, r->preset) : "LONG_FAST",
                  (unsigned long)r->hop_limit);
        bool warn = r->power_saving || r->managed;
        gfx_textf(8, y += 18, warn ? C_RED : C_DIM, C_BG, 1, 464, TXT_LINK_SERIAL, (unsigned long)r->serial_rxd,
                  (unsigned long)r->serial_txd, r->power_saving ? TXT_LINK_POWER_SAVING : "",
                  r->managed ? TXT_LINK_MANAGED : "");
    } else {
        gfx_text(8, y += 18, TXT_LINK_SETUP, C_DIM, C_BG, 1, 464);
        gfx_text(8, y += 18, "", C_FG, C_BG, 1, 464);
        gfx_text(8, y += 18, "", C_FG, C_BG, 1, 464);
    }
    y += 6;
    gfx_textf(8, y += 18, C_DIM, C_BG, 1, 464, TXT_LINK_BYTES, (unsigned long)l->rx_bytes, (unsigned long)l->tx_bytes,
              (unsigned long)m->rx_frames, (unsigned long)m->tx_frames);
    gfx_textf(8, y += 18, m->rx_bad || l->rx_ring_full ? C_ORANGE : C_DIM, C_BG, 1, 464, TXT_LINK_ERRORS,
              (unsigned long)m->rx_bad, (unsigned long)m->rx_skipped, (unsigned long)l->line_errors,
              (unsigned long)l->rx_ring_full);
    gfx_textf(8, y += 18, C_DIM, C_BG, 1, 464, TXT_LINK_SESSIONS, (unsigned long)m->syncs, (unsigned long)m->lost,
              (unsigned long)g_comm.rx_msgs, (unsigned long)g_comm.tx_msgs);
    if (s_test)
        gfx_textf(8, y + 24, C_ACCENT, C_BG, 1, 464, TXT_LINK_BLOCKS, (unsigned long)s_sent, (unsigned long)s_ok,
                  (unsigned long)s_bad, (unsigned long)s_lost);
    else
        gfx_text(8, y + 24, s_result_txt[0] ? s_result_txt : TXT_LINK_HINT, s_result_txt[0] ? s_result_c : C_DIM,
                 C_BG, 1, 464);
}

/* why: English for the USB console, why_txt: the same on the screen */
static void stop(const char *why, const char *why_txt)
{
    if (!s_test) return;
    s_test = false;
    link_loopback(LOOP_OFF);
    uint32_t lost = s_sent - s_ok - s_bad;
    bool pass = s_sent == BLOCKS && s_ok == BLOCKS && s_bad == 0;
    unsigned long secs = (unsigned long)((mb_ms() - s_t0) / 1000u);
    if (why) {
        snprintf(s_result, sizeof(s_result), "%s", why);
        snprintf(s_result_txt, sizeof(s_result_txt), "%s", why_txt);
    } else {
        snprintf(s_result, sizeof(s_result), "%s%s: %lu good, %lu bad, %lu lost, %lu s", pass ? "PASS" : "FAIL",
                 s_internal ? " (chip only, no wire)" : "", (unsigned long)s_ok, (unsigned long)s_bad,
                 (unsigned long)lost, secs);
        snprintf(s_result_txt, sizeof(s_result_txt), TXT_LINK_RESULT, pass ? TXT_ST_PASS : TXT_ST_FAIL,
                 s_internal ? TXT_LINK_CHIP_ONLY : "", (unsigned long)s_ok, (unsigned long)s_bad,
                 (unsigned long)lost, secs);
    }
    s_result_c = pass ? C_GREEN : C_RED;
    printf("[loopback] %s\n", s_result);
    draw_labels();
}

static void start(bool internal)
{
    s_internal = internal;
    s_test = true;
    s_sent = s_ok = s_bad = s_lost = s_next_seq = 0;
    s_n = 0;
    s_t0 = s_last_rx = mb_ms();
    s_result[0] = s_result_txt[0] = '\0';
    mtc_link(&g_comm.mt, false, s_t0);
    link_loopback(s_internal ? LOOP_INTERNAL : LOOP_WIRE);
    draw_labels();
}

static void block(uint8_t b[BLEN], uint32_t seq)
{
    wr16(b, 0xA55A);
    wr32(b + 2, seq);
    for (int i = 6; i < BLEN - 4; i++) b[i] = (uint8_t)(seq * 31u + (uint32_t)i * 7u);
    wr32(b + BLEN - 4, crc32_update(0, b, BLEN - 4));
}

static void test_tick(uint32_t ms)
{
    uint8_t b[BLEN], in[256];
    while (s_sent < BLOCKS && link_tx_free() >= BLEN) {
        block(b, s_sent);
        link_write(b, BLEN);
        s_sent++;
    }
    size_t n;
    while ((n = link_read(in, sizeof(in))) > 0) {
        s_last_rx = ms;
        for (size_t i = 0; i < n; i++) {
            s_rx[s_n++] = in[i];
            if (s_n == 1 && s_rx[0] != 0x5A) s_n = 0;
            else if (s_n == 2 && s_rx[1] != 0xA5) s_n = 0;
            else if (s_n == BLEN) {
                s_n = 0;
                uint32_t seq = rd32(s_rx + 2);
                if (crc32_update(0, s_rx, BLEN - 4) != rd32(s_rx + BLEN - 4)) s_bad++;
                else {
                    if (seq > s_next_seq) s_lost += seq - s_next_seq;
                    s_next_seq = seq + 1;
                    s_ok++;
                }
            }
        }
    }
    if (s_ok + s_bad == BLOCKS || (s_sent == BLOCKS && ms - s_last_rx > 1500)) stop(NULL, NULL);
    else if (ms - s_last_rx > 3000) stop("Nothing came back: is GP4 connected to GP5?", TXT_LINK_NO_ECHO);
}

static void enter(void)
{
    s_result[0] = s_result_txt[0] = '\0';
    lcd_fill_screen(C_BG);
    mb_header(TXT_LINK_TITLE);
    draw_labels();
    ui_draw_btn(&k_btns[1], false);
    draw_values();
}

static void leave(void)
{
    if (s_test) stop("Stopped.", TXT_LINK_STOPPED);
}

static void tick(uint64_t now)
{
    uint32_t ms = (uint32_t)(now / 1000u);
    mb_status_tick();
    if (s_test) {
        test_tick(ms);
    } else { /* mb_service() leaves the line to this page */
        uint8_t in[256];
        size_t n;
        if (link_service(ms)) mtc_link(&g_comm.mt, link_present(), ms);
        while ((n = link_read(in, sizeof(in))) > 0) comm_rx(&g_comm, in, n, ms);
    }
    if (ms - s_t > 300) {
        s_t = ms;
        draw_values();
    }
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        ui_goto(&page_menu);
        return;
    }
    int id = ui_btn_event(k_btns, 2, ev);
    if (id == B_LOOP) {
        if (s_test) stop("Stopped.", TXT_LINK_STOPPED);
        else start(false);
    } else if (id == B_RECONNECT && !s_test && link_present()) {
        mtc_start(&g_comm.mt, mb_ms());
    }
}

const page_t page_link = {"link", enter, leave, tick, touch};

void link_test_internal(void)
{
    if (ui_current() != &page_link) ui_goto(&page_link);
    if (!s_test) start(true);
}

void link_test_print(void)
{
    const link_stats_t *l = link_stats();
    printf("loopback: %s, sent %lu, good %lu, bad %lu, lost %lu; line errors %lu, overruns %lu; %s\n",
           s_test ? "running" : "idle", (unsigned long)s_sent, (unsigned long)s_ok, (unsigned long)s_bad,
           (unsigned long)s_lost, (unsigned long)l->line_errors, (unsigned long)l->rx_ring_full, s_result);
}

/* -------------------------------------------------------------- 12 WIRING */
static void w_enter(void)
{
    static const struct { uint16_t c; const char *t; } k[] = {
        {C_FG, TXT_WIRE_BOTH_OFF},
        {C_DIM, TXT_WIRE_HEAD},
        {C_WHITE, TXT_WIRE_GND},
        {C_RED, TXT_WIRE_3V3},
        {C_WHITE, TXT_WIRE_TX},
        {C_WHITE, TXT_WIRE_RX},
        {C_DIM, TXT_WIRE_CONTACTS},
        {C_DIM, TXT_WIRE_METER},
        {C_RED, TXT_WIRE_NEVER},
        {C_FG, TXT_WIRE_ONCE},
        {C_WHITE, TXT_WIRE_CMD},
        {C_DIM, TXT_WIRE_REST1},
        {C_DIM, TXT_WIRE_REST2},
        {C_DIM, TXT_WIRE_REST3},
    };
    lcd_fill_screen(C_BG);
    mb_header(TXT_WIRE_TITLE);
    for (unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) gfx_text(8, 40 + (int)i * 19, k[i].t, k[i].c, C_BG, 1, 0);
}

static void w_tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
}

static void w_touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) ui_goto(&page_menu);
}

const page_t page_wiring = {"wiring", w_enter, NULL, w_tick, w_touch};
