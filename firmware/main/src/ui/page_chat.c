/*
 * Communication mode: the chat. Newest message at the bottom; scroll with the
 * arrows, by dragging, or with the UP and DOWN keys. Tapping a message chooses
 * its author as the recipient.
 */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "pico/stdlib.h"

#define Y0 36
#define ROWS 15
#define COLS 53
#define X0 6
#define TEXT_W (COLS * 8)
#define MAX_LINES 5

static uint32_t s_to = MTC_BROADCAST;
static int s_scroll;            /* lines up from the newest */
static int s_total;             /* lines in the whole history */
static uint32_t s_gen, s_peers_gen, s_last, s_row_serial[ROWS];
static keywatch_t s_keys;
static int16_t s_drag_y;
static int s_drag_scroll;
static bool s_drag, s_dragged;
static char s_draft[MBP_TEXT_MAX + 1];
static bool s_writing;          /* the text page is open for us */

enum { B_TO = 1, B_WRITE, B_PEOPLE, B_UP, B_DOWN, B_END };
static char s_to_label[MBP_NICK_MAX + 32]; /* UTF-8: 2 bytes a Cyrillic letter */
static const ui_btn_t k_btns[] = {
    {{4, 282, 188, 36}, s_to_label, B_TO},
    {{196, 282, 180, 36}, TXT_CHAT_WRITE, B_WRITE},
    {{380, 282, 96, 36}, TXT_CHAT_PEOPLE, B_PEOPLE},
    {{438, 36, 40, 76}, "▲", B_UP},
    {{438, 116, 40, 76}, "▼", B_DOWN},
    {{438, 196, 40, 76}, TXT_CHAT_END, B_END},
};
#define NBTN 6

static const char *status_mark(const chat_msg_t *m, uint16_t *c)
{
    *c = C_DIM;
    switch (m->status) {
    case CS_QUEUED: return m->err == MT_ERR_DUTY_CYCLE ? TXT_CHAT_WAITING_AIRTIME : TXT_CHAT_WAITING;
    case CS_SENT: return TXT_CHAT_SENT;
    case CS_HEARD: *c = C_FG; return m->err ? TXT_CHAT_AT_RADIO : TXT_CHAT_ON_AIR;
    case CS_READ: *c = C_FG; return TXT_CHAT_RECEIVED;
    case CS_FAILED: *c = C_RED; return NULL; /* with the reason, see draw_row() */
    default: return "";
    }
}

/* Why a message was not delivered, as the screen shows it. The USB console
 * keeps mt_err_name(). */
static const char *err_text(uint32_t e)
{
    switch (e) {
    case MT_ERR_NONE: return TXT_CHAT_ERR_OK;
    case MT_ERR_NO_ROUTE: return TXT_CHAT_ERR_NO_ROUTE;
    case MT_ERR_GOT_NAK: return TXT_CHAT_ERR_REFUSED;
    case MT_ERR_TIMEOUT: return TXT_CHAT_ERR_TIMEOUT;
    case MT_ERR_NO_INTERFACE: return TXT_CHAT_ERR_RADIO_OFF;
    case MT_ERR_MAX_RETRANSMIT: return TXT_CHAT_ERR_NOBODY;
    case MT_ERR_NO_CHANNEL: return TXT_CHAT_ERR_CHANNEL;
    case MT_ERR_TOO_LARGE: return TXT_CHAT_ERR_TOO_LONG;
    case MT_ERR_NO_RESPONSE: return TXT_CHAT_ERR_NO_RESPONSE;
    case MT_ERR_DUTY_CYCLE: return TXT_CHAT_ERR_AIRTIME;
    case MT_ERR_PKI_FAILED:
    case MT_ERR_PKI_UNKNOWN_PUBKEY:
    case MT_ERR_PKI_SEND_FAIL: return TXT_CHAT_ERR_NODE_KEY;
    default: return TXT_CHAT_ERR_RADIO;
    }
}

static void draw_row(int row, const chat_msg_t *m, int line, const uint16_t *at, int n)
{
    int y = Y0 + row * 16;
    static char buf[MBP_TEXT_MAX + 80];
    if (!m) {
        s_row_serial[row] = 0;
        lcd_fill_rect(0, y, 436, 16, C_BG);
        return;
    }
    s_row_serial[row] = m->serial;
    lcd_fill_rect(0, y, X0, 16, C_BG);
    if (line == 0) { /* time, from, to, delivery */
        char t[6];
        mb_time_text(m->unix_s, t);
        int x = X0 + gfx_textf(X0, y, C_DIM, C_BG, 1, 0, "%s ", t);
        if (m->out) {
            uint16_t c;
            const char *st = status_mark(m, &c);
            x += gfx_textf(x, y, C_CYAN, C_BG, 1, 0, TXT_CHAT_ME_TO, m->direct ? m->nick : TXT_CHAT_ALL);
            if (st) gfx_text(x, y, st, c, C_BG, 1, X0 + TEXT_W + 6 - x);
            else gfx_textf(x, y, c, C_BG, 1, X0 + TEXT_W + 6 - x, "✗ %s", err_text(m->err));
        } else {
            gfx_textf(x, y, C_ACCENT, C_BG, 1, X0 + TEXT_W + 6 - x, "%s%s%s", m->nick,
                      m->direct ? TXT_CHAT_TO_ME : "", m->plain ? TXT_CHAT_MESHTASTIC : "");
        }
        return;
    }
    size_t a = at[line - 1], b = line < n ? at[line] : strlen(m->text);
    memcpy(buf, m->text + a, b - a);
    buf[b - a] = '\0';
    lcd_fill_rect(X0, y, 16, 16, C_BG);
    gfx_text(X0 + 16, y, buf, m->out ? C_FG : C_WHITE, C_BG, 1, TEXT_W - 10);
}

static void draw_messages(void)
{
    chatlog_t *c = &g_comm.chat;
    uint16_t at[MAX_LINES];
    int total = 0;
    for (uint32_t s = chat_first(c); s && s <= c->last; s++)
        total += 1 + text_wrap(chat_get(c, s)->text, COLS - 2, mb_cell_w, at, MAX_LINES);
    /* new messages do not move the text while the user reads older ones */
    if (s_scroll > 0 && total > s_total) s_scroll += total - s_total;
    s_total = total;
    int most = total > ROWS ? total - ROWS : 0;
    if (s_scroll > most) s_scroll = most;
    if (s_scroll < 0) s_scroll = 0;
    if (!total) {
        for (int r = 0; r < ROWS; r++) draw_row(r, NULL, 0, NULL, 0);
        gfx_text(X0, Y0 + 32, TXT_CHAT_NO_MESSAGES, C_DIM, C_BG, 1, 0);
        gfx_text(X0, Y0 + 56, mtc_ready(&g_comm.mt) ? TXT_CHAT_EMPTY_HINT : TXT_CHAT_NO_RADIO_HINT, C_DIM, C_BG,
                 1, 0);
    } else {
        int row = ROWS - 1 + s_scroll; /* row of the line being placed, newest first */
        if (total < ROWS) row = total - 1;
        int used = row;
        for (uint32_t s = c->last; s >= chat_first(c) && s && row >= 0; s--) {
            chat_msg_t *m = chat_get(c, s);
            int n = text_wrap(m->text, COLS - 2, mb_cell_w, at, MAX_LINES);
            for (int l = n; l >= 0; l--, row--)
                if (row >= 0 && row < ROWS) draw_row(row, m, l, at, n);
        }
        for (int r = used + 1; r < ROWS; r++) draw_row(r, NULL, 0, NULL, 0);
    }
    /* position in the history */
    int h = ROWS * 16, bar = total > ROWS ? h * ROWS / total : h;
    int y = total > ROWS ? (h - bar) * (most - s_scroll) / most : 0;
    lcd_fill_rect(433, Y0, 3, y, C_PANEL);
    lcd_fill_rect(433, Y0 + y, 3, bar, C_DIM);
    lcd_fill_rect(433, Y0 + y + bar, 3, h - y - bar, C_PANEL);
    s_gen = c->gen;
    s_last = c->last;
}

static void draw_recipient(void)
{
    char n[MBP_NICK_MAX + 8];
    if (s_to == MTC_BROADCAST) snprintf(n, sizeof(n), "%s", TXT_PPL_EVERYONE);
    else roster_label(&g_comm.peers, s_to, n, sizeof(n));
    snprintf(s_to_label, sizeof(s_to_label), TXT_CHAT_TO, n);
    while (gfx_text_width(s_to_label, 1) > 180) { /* shorten at a character border */
        size_t k = strlen(s_to_label) - 1;
        while (k && ((uint8_t)s_to_label[k] & 0xC0) == 0x80) k--;
        s_to_label[k] = '\0';
    }
    ui_draw_btn(&k_btns[0], false);
}

void chat_set_recipient(uint32_t node)
{
    s_to = node;
}

void page_chat_header(void)
{
    mb_tabs();
}

static void enter(void)
{
    if (s_writing) { /* left the text page with the mode button: keep the draft */
        snprintf(s_draft, sizeof(s_draft), "%s", kbd_text());
        s_writing = false;
    }
    g_comm.unread = 0;
    s_drag = false;
    keys_sync(&s_keys);
    lcd_fill_screen(C_BG);
    page_chat_header();
    draw_recipient();
    ui_draw_btns(k_btns + 1, NBTN - 1);
    draw_messages();
    s_peers_gen = g_comm.peers.gen;
}

static void scroll(int lines)
{
    int old = s_scroll;
    s_scroll += lines;
    int most = s_total > ROWS ? s_total - ROWS : 0;
    if (s_scroll > most) s_scroll = most;
    if (s_scroll < 0) s_scroll = 0;
    if (s_scroll != old) draw_messages();
}

static void written(const char *text);

static void write_open(void)
{
    static kbd_req_t r;
    memset(&r, 0, sizeof(r));
    r.title = s_to_label;
    r.hint = TXT_CHAT_HINT;
    r.ok = TXT_CHAT_SEND;
    r.max_bytes = MBP_TEXT_MAX;
    r.done = written;
    snprintf(r.initial, sizeof(r.initial), "%s", s_draft);
    s_writing = true;
    kbd_open(&r);
}

static void tick(uint64_t now)
{
    (void)now;
    mb_status_tick();
    if (g_comm.chat.gen != s_gen && !s_drag) {
        g_comm.unread = 0;
        draw_messages();
    }
    if (g_comm.peers.gen != s_peers_gen) {
        s_peers_gen = g_comm.peers.gen;
        draw_recipient();
    }
    if (keys_button(&s_keys, BTN_A)) { /* first: the key setup may give A to UP or DOWN */
        write_open();
        return;
    }
    if (keys_pressed(&s_keys, KF_UP)) scroll(3);
    if (keys_pressed(&s_keys, KF_DOWN)) scroll(-3);
}

static void written(const char *text)
{
    s_writing = false;
    if (!text) { /* BACK keeps the draft for the next time */
        snprintf(s_draft, sizeof(s_draft), "%s", kbd_text());
    } else if (text[0]) {
        if (comm_chat(&g_comm, s_to, text, mb_ms())) {
            s_draft[0] = '\0';
            s_scroll = 0;
        } else {
            snprintf(s_draft, sizeof(s_draft), "%s", text);
        }
    }
    bool full = text && text[0] && s_draft[0];
    ui_goto(&page_chat);
    if (full) toast(C_ORANGE, TXT_CHAT_QUEUE_FULL);
}

static void chosen(uint32_t node)
{
    if (node) s_to = node;
    ui_goto(&page_chat);
}

static void touch(const touch_ev_t *ev)
{
    int tab = mb_tabs_touch(ev);
    if (tab >= 0) {
        mode_open((mb_mode_t)tab);
        return;
    }
    switch (ui_btn_event(k_btns, NBTN, ev)) {
    case B_WRITE: write_open(); return;
    case B_TO:
    case B_PEOPLE:
        people_open(TXT_CHAT_WHO_TO, TXT_PPL_EVERYONE, chosen);
        return;
    case B_UP: scroll(ROWS - 3); return;
    case B_DOWN: scroll(-(ROWS - 3)); return;
    case B_END: scroll(-100000); return;
    }
    if (ev->type == TE_DOWN) {
        s_drag = ev->x < 430 && ev->y >= Y0 && ev->y < Y0 + ROWS * 16;
        s_dragged = false;
        s_drag_y = ev->y;
        s_drag_scroll = s_scroll;
    } else if (ev->type == TE_MOVE && s_drag) {
        int want = s_drag_scroll + (ev->y - s_drag_y) / 16;
        if (want != s_scroll && (s_dragged || ev->y - s_drag_y > 12 || s_drag_y - ev->y > 12)) {
            s_dragged = true;
            scroll(want - s_scroll);
        }
    } else if (ev->type == TE_UP && s_drag) {
        s_drag = false;
        int row = (s_drag_y - Y0) / 16;
        chat_msg_t *m = s_dragged || row < 0 || row >= ROWS ? NULL : chat_get(&g_comm.chat, s_row_serial[row]);
        if (m && m->node) {
            s_to = m->node;
            draw_recipient();
        }
    }
}

const page_t page_chat = {"chat", enter, NULL, tick, touch};
