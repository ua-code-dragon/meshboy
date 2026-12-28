#include "mb.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "config.h"
#include "core/utf8.h"
#include "hal/buttons.h"
#include "hal/link_uart.h"
#include "hal/outputs.h"
#include "hal/sysinfo.h"
#include "lang/mb_lang.h"
#include "pico/stdlib.h"
#include "ui/page_adkey.h"
#include "ui/page_game.h"
#include "ui/screensaver.h"

comm_t g_comm;
gpair_t g_pair;
ckpair_t g_ck;
dtpair_t g_dt;
mb_settings_t g_set;
bool g_autoplay;

static gp_rules_t s_ck_rules, s_dt_rules;
static const gp_rules_t *s_rules[3];
static bool s_saved;

static struct {
    char text[192]; /* a name and a whole chat message; UTF-8 */
    uint16_t color;
    uint32_t until;
    bool on;
    const page_t *page;
} s_toast;

uint32_t mb_ms(void)
{
    return (uint32_t)(time_us_64() / 1000u);
}

/* ------------------------------------------------------------- services */
static void uart_write(void *ctx, const uint8_t *d, size_t n)
{
    (void)ctx;
    link_write(d, n);
}

static mbp_ack_t on_game(void *ctx, uint32_t node, const mbp_msg_t *m)
{
    (void)ctx;
    return gp_on_game(&g_pair, node, m);
}

static void on_game_tx(void *ctx, uint32_t h, uint8_t type, comm_tx_t r, uint8_t ack)
{
    (void)ctx;
    gp_on_tx(&g_pair, h, type, r, ack);
}

static void on_chat(void *ctx, const chat_msg_t *m)
{
    (void)ctx;
    printf("[chat] %s%s: %s\n", m->nick, m->direct ? " -> me" : m->plain ? " (mesh)" : "", m->text);
    saver_activity(time_us_64());
    beep(1800, 60);
    if (ui_current() == &page_chat) g_comm.unread = 0;
    else toast(C_ACCENT, "%s: %s", m->nick, m->text);
}

static void peer_name(char *out, size_t cap)
{
    roster_label(&g_comm.peers, g_pair.peer, out, cap);
}

static void on_pair(void *ctx, gp_event_t e)
{
    char n[40] = "";
    (void)ctx;
    if (g_pair.peer && g_pair.peer != MTC_BROADCAST) peer_name(n, sizeof(n));
    printf("[game] event %d, state %s, peer %s, move %u, %s\n", (int)e, gp_state_name(g_pair.st), n,
           g_pair.ply, g_pair.st == GP_OVER ? mbp_reason_name(g_pair.reason) : "");
    saver_activity(time_us_64());
    bool here = ui_current() == (g_pair.r && g_pair.r->game == MBG_DOTS ? &page_dots : &page_checkers);
    switch (e) {
    case GPE_INVITE:
        for (int i = 0; i < GP_INVITES; i++)
            if (g_pair.inv[i].used) roster_label(&g_comm.peers, g_pair.inv[i].node, n, sizeof(n));
        beep(2200, 150);
        if (ui_current() != &page_games) toast(C_ACCENT, TXT_MB_INVITED, n);
        break;
    case GPE_SEATED:
        beep(2200, 80);
        if (!here) toast(C_FG, g_pair.host ? TXT_MB_ACCEPTED : TXT_MB_SEATED, n);
        break;
    case GPE_STARTED:
    case GPE_RESTORED:
        beep(2700, 80);
        if (!here) toast(C_FG, TXT_MB_STARTED, n);
        break;
    case GPE_PEER_MOVE:
        beep(1500, 50);
        if (!here) toast(C_FG, TXT_MB_MOVED, n);
        break;
    case GPE_CLOSED:
        beep(700, 120);
        if (!here) toast(C_ORANGE, TXT_MB_GAME_OVER, mb_reason_text(g_pair.reason));
        break;
    case GPE_STALLED:
        if (!here) toast(C_ORANGE, TXT_MB_NO_ANSWER, n);
        break;
    }
}

void mb_init(void)
{
    const sysinfo_t *si = sysinfo_get();
    s_saved = persist_load(PERSIST_SLOT_MESHBOY, MBS_MAGIC, MBS_VERSION, &g_set, sizeof(g_set), NULL) ==
                  PERSIST_OK && mbs_valid(&g_set);
    if (!s_saved) mbs_default(&g_set, si->board_id);
    /* records of 0.2.0 before the standard key: "keep the key of the radio" */
    if (g_set.key_mode == MBS_KEY_KEEP) mbs_key_standard(&g_set);
    /* different in every device and at every start */
    uint32_t seed = (uint32_t)time_us_64() * 2654435761u;
    for (const char *p = si->board_id; *p; p++) seed = seed * 31u + (uint8_t)*p;
    seed ^= (uint32_t)adk_rt_last_filtered() << 7;
    const comm_hooks_t h = {on_game, on_game_tx, on_chat, NULL};
    comm_init(&g_comm, uart_write, &h, seed);
    comm_set_nick(&g_comm, g_set.nick);
    ckpair_rules(&s_ck_rules, &g_ck);
    dtpair_rules(&s_dt_rules, &g_dt);
    s_rules[0] = &s_ck_rules;
    s_rules[1] = &s_dt_rules;
    gp_init(&g_pair, &g_comm, s_rules, seed ^ 0x5BD1E995u);
    g_pair.on_event = on_pair;
    link_init();
    buttons_init();
}

persist_status_t mb_save_settings(void)
{
    persist_status_t st = persist_save(PERSIST_SLOT_MESHBOY, MBS_MAGIC, MBS_VERSION, &g_set, sizeof(g_set));
    if (st == PERSIST_OK) s_saved = true;
    return st;
}

persist_status_t mb_save_board(void)
{
    mb_settings_t s;
    if (persist_load(PERSIST_SLOT_MESHBOY, MBS_MAGIC, MBS_VERSION, &s, sizeof(s), NULL) != PERSIST_OK || !mbs_valid(&s))
        mbs_default(&s, sysinfo_get()->board_id);
    s.board_dark = g_set.board_dark;
    persist_status_t st = persist_save(PERSIST_SLOT_MESHBOY, MBS_MAGIC, MBS_VERSION, &s, sizeof(s));
    if (st == PERSIST_OK) s_saved = true;
    return st;
}

bool mb_settings_saved(void)
{
    return s_saved;
}

static void toast_tick(void);
static void autoplay(void);
static void buttons_act(uint64_t now);

void mb_service(uint64_t now)
{
    static uint8_t in[256];
    uint32_t ms = (uint32_t)(now / 1000u);
    static bool hello_due;
    static uint32_t hello_at;
    if (ui_current() != &page_link) { /* the link page may run the loopback test */
        if (link_service(ms)) {
            printf("[radio] line %s\n", link_present() ? "up" : "down");
            mtc_link(&g_comm.mt, link_present(), ms);
        }
        size_t n;
        while ((n = link_read(in, sizeof(in))) > 0) comm_rx(&g_comm, in, n, ms);
    }
    static mtc_state_t last;
    if (g_comm.mt.st != last) {
        printf("[radio] %s\n", mtc_state_name(g_comm.mt.st));
        if (g_comm.mt.st == MTC_READY && !hello_at) { /* introduce ourselves once per start */
            hello_due = true;
            hello_at = ms + 2000u + (uint32_t)(now & 0xFFFu);
        }
        last = g_comm.mt.st;
    }
    if (hello_due && (int32_t)(ms - hello_at) >= 0) {
        hello_due = false;
        comm_hello(&g_comm, true, ms);
    }
    comm_tick(&g_comm, ms);
    gp_tick(&g_pair, ms);
    checkers_solo_service();
    dots_solo_service();
    if (g_autoplay) autoplay();
    buttons_act(now);
    toast_tick();
}

/* MODE works on every page. B is BACK on the pages listed here; the games read
 * A and B through the key map (keys_pressed), the chat and the keyboard use A.
 * The test pages get neither: a tap made up here could spoil a touch calibration. */
static void buttons_act(uint64_t now)
{
    static const page_t *const k_back[] = {&page_comm, &page_people, &page_kbd, &page_link, &page_wiring};
    static keywatch_t k;
    static bool started;
    if (!started) { /* presses during the start screen do not count */
        started = true;
        keys_sync(&k);
    }
    bool a = keys_button(&k, BTN_A), b = keys_button(&k, BTN_B), mode = keys_button(&k, BTN_MODE);
    if (!a && !b && !mode) return;
    bool asleep = saver_active();
    saver_activity(now);
    if (asleep || ui_current() == &page_buttons) return; /* only wakes; that page shows the presses */
    if (mode) {
        beep(1200, 25);
        mode_next();
        return;
    }
    for (unsigned i = 0; b && i < sizeof(k_back) / sizeof(k_back[0]); i++)
        if (ui_current() == k_back[i]) { /* the same as touching BACK */
            touch_ev_t ev = {.type = TE_DOWN, .x = 40, .y = HEADER_H / 2, .t_us = now};
            ui_dispatch_touch(&ev);
            ev.type = TE_UP;
            ui_dispatch_touch(&ev);
            return;
        }
}

static void autoplay(void)
{
    static ck_list_t l;
    static uint32_t rng = 2463534242u;
    uint32_t ms = mb_ms();
    for (int i = 0; i < GP_INVITES; i++)
        if (g_pair.inv[i].used && !gp_busy(&g_pair)) gp_accept(&g_pair, i, ms);
    if (g_pair.st == GP_CHOOSING) gp_start(&g_pair, CK_WHITE, ms);
    if (g_pair.st != GP_PLAYING || g_pair.move_open) return;
    if (g_pair.r->game == MBG_DOTS) { /* the program, medium */
        if (g_dt.g.result == DT_ONGOING && g_dt.g.side == g_dt.my_colour)
            dtpair_play(&g_dt, &g_pair, dt_ai(&g_dt.g, 1, rng++), ms);
        return;
    }
    if (g_ck.g.result != CK_ONGOING || g_ck.g.b.side != g_ck.my_colour) return;
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    ck_moves(&g_ck.g.b, &l);
    if (l.n) {
        static ck_move_t m;
        m = l.m[rng % (unsigned)l.n];
        ckpair_play(&g_ck, &g_pair, &m, ms);
    }
}

/* ---------------------------------------------------------------- modes */
static mb_mode_t s_keep;

void mode_keep(void)
{
    s_keep = mode_current();
}

mb_mode_t mode_current(void)
{
    const page_t *p = ui_current();
    if (p == &page_chat) return MODE_CHAT;
    if (p == &page_games || p == &page_game || p == &page_checkers || p == &page_dots || p == &page_bricks ||
        p == &page_keys) return MODE_GAMES;
    if (p == &page_people || p == &page_kbd) return s_keep;
    return MODE_CONFIG;
}

void mode_open(mb_mode_t m)
{
    switch (m) {
    case MODE_CHAT: ui_goto(&page_chat); break;
    case MODE_GAMES: games_resume(); break; /* straight back to a game that is going on */
    default: ui_goto(&page_menu); break;
    }
}

void mode_next(void)
{
    mode_open((mb_mode_t)((mode_current() + 1) % MODE_COUNT));
}

/* --------------------------------------------------------------- header */
static const ui_btn_t k_tabs[MODE_COUNT] = {
    {{0, 0, 84, HEADER_H}, TXT_MB_TAB_CONFIG, MODE_CONFIG},
    {{86, 0, 84, HEADER_H}, TXT_MB_TAB_CHAT, MODE_CHAT},
    {{172, 0, 84, HEADER_H}, TXT_MB_TAB_GAMES, MODE_GAMES},
};
#define ST_X 264
#define ST_W (LCD_W - ST_X - 4)
static int s_tab_down = -1;
static char s_status[64]; /* UTF-8: 2 bytes a Cyrillic letter */
static uint32_t s_status_t;

void mb_tabs(void)
{
    mb_mode_t cur = mode_current();
    lcd_fill_rect(0, 0, LCD_W, HEADER_H, C_PANEL);
    gfx_hline(0, HEADER_H, LCD_W, C_DIM);
    lcd_fill_rect(0, HEADER_H + 1, LCD_W, 1, C_BG);
    for (int i = 0; i < MODE_COUNT; i++) {
        bool a = i == (int)cur;
        gfx_button(&k_tabs[i].r, k_tabs[i].label, a ? C_BG : C_FG, a ? C_FG : C_PANEL, a ? C_FG : C_DIM, 1);
    }
    s_status[0] = '\0';
    s_tab_down = -1;
    mb_status_tick();
}

int mb_tabs_touch(const touch_ev_t *ev)
{
    if (ev->type == TE_DOWN) {
        s_tab_down = -1;
        for (int i = 0; i < MODE_COUNT; i++)
            if (rect_hit(&k_tabs[i].r, ev->x, ev->y)) s_tab_down = i;
    } else if (ev->type == TE_UP && s_tab_down >= 0) {
        int i = s_tab_down;
        s_tab_down = -1;
        if (rect_hit(&k_tabs[i].r, ev->x, ev->y) && i != (int)mode_current()) return i;
    }
    return -1;
}

void mb_header(const char *title)
{
    ui_header(title, true);
    s_status[0] = '\0';
    mb_status_tick();
}

void mb_time_text(uint32_t u, char out[6])
{
    if (!u) {
        memcpy(out, "--:--", 6);
        return;
    }
    uint32_t m = (uint32_t)((int64_t)u / 60 + g_set.tz_min) % 1440u;
    out[0] = (char)('0' + m / 600u);
    out[1] = (char)('0' + m / 60u % 10u);
    out[2] = ':';
    out[3] = (char)('0' + m % 60u / 10u);
    out[4] = (char)('0' + m % 10u);
    out[5] = '\0';
}

void mb_status_tick(void)
{
    uint32_t ms = mb_ms();
    if (s_toast.on || (s_status[0] && ms - s_status_t < 250)) return;
    s_status_t = ms;
    char t[6], s[64], msg[24] = "";
    uint16_t c;
    const char *r;
    switch (g_comm.mt.st) {
    case MTC_READY: r = TXT_MB_RADIO_OK; c = C_FG; break;
    case MTC_OFF: r = TXT_MB_NO_RADIO; c = C_ORANGE; break;
    default: r = TXT_MB_RADIO_WAIT; c = C_ACCENT; break;
    }
    mb_time_text(comm_unix(&g_comm, ms), t);
    if (g_comm.unread) snprintf(msg, sizeof(msg), TXT_MB_NEW, (unsigned long)(g_comm.unread > 99 ? 99 : g_comm.unread));
    snprintf(s, sizeof(s), "%s%s  %s", msg, r, t);
    if (strcmp(s, s_status) == 0) return;
    snprintf(s_status, sizeof(s_status), "%s", s);
    int w = gfx_text_width(s, 1);
    if (w > ST_W) w = ST_W;
    static int s_was;
    if (w < s_was) lcd_fill_rect(LCD_W - 4 - s_was, 7, s_was - w, 16, C_PANEL);
    s_was = w;
    gfx_text(LCD_W - 4 - w, 7, s, g_comm.unread ? C_ACCENT : c, C_PANEL, 1, w);
}

/* --------------------------------------------------------------- notices */
typedef struct {
    const page_t *page;
    void (*header)(void);
} hdr_t;
static const hdr_t k_hdr[] = {
    {&page_menu, page_menu_header}, {&page_comm, page_comm_header}, {&page_chat, page_chat_header},
    {&page_people, page_people_header}, {&page_games, page_games_header},
    {&page_checkers, page_checkers_header}, {&page_dots, page_dots_header}, {&page_game, page_game_header},
    {&page_bricks, page_bricks_header},
    {&page_kbd, page_kbd_header}, {&page_keys, page_keys_header},
};

static void (*header_of(const page_t *p))(void)
{
    for (unsigned i = 0; i < sizeof(k_hdr) / sizeof(k_hdr[0]); i++)
        if (k_hdr[i].page == p) return k_hdr[i].header;
    return NULL;
}

void toast(uint16_t color, const char *fmt, ...)
{
    va_list ap;
    const page_t *p = ui_current();
    if (!p || !header_of(p) || saver_active()) return;
    va_start(ap, fmt);
    vsnprintf(s_toast.text, sizeof(s_toast.text), fmt, ap);
    va_end(ap);
    utf8_trim_partial(s_toast.text); /* a long message: no half letter at the end */
    s_toast.color = color;
    s_toast.until = mb_ms() + CFG_TOAST_MS;
    s_toast.on = true;
    s_toast.page = p;
    lcd_fill_rect(0, 0, LCD_W, HEADER_H, color);
    gfx_text(8, 7, s_toast.text, C_BG, color, 1, LCD_W - 16);
}

bool toast_active(void)
{
    return s_toast.on;
}

static void toast_tick(void)
{
    if (!s_toast.on) return;
    if (ui_current() != s_toast.page) { /* the new page has drawn its own header */
        s_toast.on = false;
        return;
    }
    if ((int32_t)(mb_ms() - s_toast.until) < 0) return;
    s_toast.on = false;
    void (*h)(void) = header_of(s_toast.page);
    if (h) h();
}

void beep(uint32_t hz, uint32_t ms)
{
    if (g_set.sound) buzzer_beep(hz, ms);
}

int mb_cell_w(uint32_t cp)
{
    char b[5] = {0};
    utf8_encode(cp, b);
    return gfx_text_width(b, 1) / 8;
}

/* ----------------------------------------------------------------- keys */
static keymap_t s_map;
static bool s_map_read, s_map_saved;
static uint32_t s_sim_n[KI_AD_LAST + 1], s_sim_until; /* AD keys pressed over USB */
static uint8_t s_sim_key;

const keymap_t *keys_map(void)
{
    if (!s_map_read) {
        s_map_read = true;
        s_map_saved = persist_load(PERSIST_SLOT_KEYS, KEYMAP_MAGIC, KEYMAP_VERSION, &s_map, sizeof(s_map), NULL) ==
                      PERSIST_OK && keymap_valid(&s_map);
        if (!s_map_saved) keymap_default(&s_map);
    }
    return &s_map;
}

bool keys_map_saved(void)
{
    keys_map();
    return s_map_saved;
}

persist_status_t keys_map_save(const keymap_t *m)
{
    s_map = *m;
    s_map_read = true;
    persist_status_t st = persist_save(PERSIST_SLOT_KEYS, KEYMAP_MAGIC, KEYMAP_VERSION, &s_map, sizeof(s_map));
    s_map_saved = st == PERSIST_OK;
    return st;
}

const char *keys_label(int in)
{
    static const char *const k[KI_LAST + 1] = {"?", "K1", "K2", "K3", "K4", "K5", "A", "B"};
    if (in >= 1 && in <= KI_AD_LAST && adk_rt_ready()) return adk_state_label(adk_rt_cal(), (uint8_t)in);
    return in >= 1 && in <= KI_LAST ? k[in] : k[0];
}

const char *keys_func_text(int f)
{
    static const char *const k[KF_COUNT] = {TXT_KEYS_F_LEFT, TXT_GAME_F_UP, TXT_GAME_F_DOWN, TXT_KEYS_F_RIGHT,
                                            TXT_KEYS_F_ENTER, TXT_GAME_F_FIRE, TXT_GAME_F_BOMB};
    return f >= 0 && f < KF_COUNT ? k[f] : "-";
}

static uint32_t ad_presses(int in)
{
    return adk_rt_key_presses((uint8_t)in) + s_sim_n[in];
}

void keys_simulate(int in)
{
    if (in == KI_A || in == KI_B) button_simulate(in == KI_A ? BTN_A : BTN_B);
    if (in < 1 || in > KI_AD_LAST) return;
    s_sim_n[in]++;
    s_sim_key = (uint8_t)in;
    s_sim_until = mb_ms() + 120;
}

void keys_sync(keywatch_t *k)
{
    for (int i = 1; i <= KI_AD_LAST; i++) k->n[i] = ad_presses(i);
    for (int i = 0; i < BTN_COUNT; i++) k->b[i] = button_presses((btn_id_t)i);
}

bool keys_button(keywatch_t *k, btn_id_t b)
{
    uint32_t n = button_presses(b);
    if (n == k->b[b]) return false;
    k->b[b] = n;
    return true;
}

bool keys_input(keywatch_t *k, int in)
{
    if (in == KI_A || in == KI_B) return keys_button(k, in == KI_A ? BTN_A : BTN_B);
    uint32_t n = ad_presses(in);
    if (n == k->n[in]) return false;
    k->n[in] = n;
    return true;
}

bool keys_pressed(keywatch_t *k, key_func_t f)
{
    return keys_input(k, keys_map()->in[f]);
}

bool keys_held(key_func_t f)
{
    int in = keys_map()->in[f];
    if (in == KI_A || in == KI_B) return button_down(in == KI_A ? BTN_A : BTN_B);
    if (s_sim_key == in && (int32_t)(mb_ms() - s_sim_until) < 0) return true;
    return adk_rt_held() == in;
}
