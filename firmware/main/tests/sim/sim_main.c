/*
 * Host UI simulation of the main firmware: the real pages, services and main
 * loop with a simulated display, touch, AD KEY, mode button and radio, and a
 * simulated friend with the same communicator code. Writes screenshots.
 * Nothing here is a measurement on hardware.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "core/results.h"
#include "hardware/gpio.h"
#include "mb.h"
#include "hal/mode_button.h"
#include "pico/stdlib.h"
#include "sim.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/page_game.h"
#include "ui/splash.h"
#include "ui/screensaver.h"
#include "ui/touch_input.h"

extern bool g_touch_down;
extern uint16_t g_touch_rx, g_touch_ry;
extern int g_adk_key;
void sim_dump_ppm(const char *path);
static const char *g_out = ".";
static int g_shot, g_ok;

/* the friend */
static fr_air_t s_air;
static fradio_t s_ra, s_rb;
static comm_t s_fc;
static gpair_t s_fg;
static ckpair_t s_fk;
static gp_rules_t s_fr;
static const gp_rules_t *s_ft[2];
static bool s_friend_plays;
static void f_write(void *c, const uint8_t *d, size_t n) { (void)c; fr_write(&s_rb, d, n); }
static void f_rx(void *c, const uint8_t *d, size_t n) { (void)c; comm_rx(&s_fc, d, n, mb_ms()); }
static mbp_ack_t f_game(void *c, uint32_t n, const mbp_msg_t *m) { (void)c; return gp_on_game(&s_fg, n, m); }
static void f_tx(void *c, uint32_t h, uint8_t t, comm_tx_t r, uint8_t a) { (void)c; gp_on_tx(&s_fg, h, t, r, a); }
static void friend_step(uint32_t ms)
{
    static ck_list_t l;
    comm_tick(&s_fc, ms);
    gp_tick(&s_fg, ms);
    if (s_friend_plays && s_fg.st == GP_PLAYING && !s_fg.move_open && s_fk.g.result == CK_ONGOING &&
        s_fk.g.b.side == s_fk.my_colour) {
        ck_moves(&s_fk.g.b, &l);
        ck_move_t m = l.m[(ms / 5) % (unsigned)l.n];
        ckpair_play(&s_fk, &s_fg, &m, ms);
    }
}

static void step_ms(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_sim_time_us += 5000;
        fr_tick(&s_air, mb_ms());
        friend_step(mb_ms());
        app_step(time_us_64());
    }
}

static void press_at(int x, int y)
{
    g_touch_ry = (uint16_t)(x * 3590 / 480 + 192);
    g_touch_rx = (uint16_t)(y * 3362 / 320 + 335);
    g_touch_down = true;
}
static void tap(int x, int y) { press_at(x, y); step_ms(120); g_touch_down = false; step_ms(80); }
static void back(void) { tap(40, 15); }
static void tab(int i) { tap(42 + 86 * i, 15); }
static void tile(int i) { tap(4 + (i % 3) * 159 + 77, 36 + (i / 3) * 66 + 30); }
static void key(int k) { g_adk_key = k; step_ms(150); g_adk_key = 0; step_ms(150); }
static void mode_press(void) { g_wire[3] = SW_GND; step_ms(100); g_wire[3] = SW_OPEN; step_ms(100); }

static void shot(const char *name)
{
    char p[256];
    snprintf(p, sizeof(p), "%s/%02d_%s.ppm", g_out, g_shot++, name);
    sim_dump_ppm(p);
}
static void expect(int cond, const char *what)
{
    printf("%s: %s\n", cond ? "OK  " : "FAIL", what);
    if (!cond) exit(1);
    g_ok++;
}
static bool wait_for(bool (*c)(void), uint32_t ms)
{
    for (uint32_t t = 0; t < ms && !c(); t += 50) step_ms(50);
    return c();
}
static bool ready(void) { return mtc_ready(&g_comm.mt) && mtc_ready(&s_fc.mt); }
static bool applied(void) { return g_comm.mt.apply >= MTC_AP_OK && mtc_ready(&g_comm.mt); }
static bool sent(void) { return comm_queued(&g_comm) == 0 && comm_queued(&s_fc) == 0; }
static bool seated(void) { return g_pair.st == GP_WAIT_START || g_pair.st == GP_CHOOSING; }
static bool playing(void) { return g_pair.st == GP_PLAYING && s_fg.st == GP_PLAYING; }
static bool my_turn(void) { return g_pair.st != GP_PLAYING || (!g_pair.move_open && g_ck.g.b.side == g_ck.my_colour); }

/* on-screen keyboard: types a string that exists on the current layout */
static const char *const k_ua[3] = {"йцукенгшщзхї", "фівапролджє", "ґячсмитьбю'"};
static const char *const k_lat[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm,.'"};
static const char *const k_num[3] = {"1234567890", "-/:;()!?@\"&", ".,"};
static void type(const char *const rows[3], const char *t)
{
    while (*t) {
        int len = (*t & 0x80) ? 2 : 1;
        if (*t == ' ') { tap(240, 290); t++; continue; }
        for (int r = 0; r < 3; r++) {

            int n = 0, at = -1;
            for (const char *p = rows[r]; *p; p += (*p & 0x80) ? 2 : 1, n++)
                if (!strncmp(p, t, (size_t)len)) at = n;

            if (rows == k_num && r == 2) n = 12; /* the row is longer than what we use */
            if (at < 0) continue;
            int kw = 480 / n > 48 ? 48 : 480 / n;
            tap((480 - kw * n) / 2 + at * kw + kw / 2, 136 + r * 44 + 22);
        }
        t += len;
    }
}
static void kbd_ok(void) { tap(444, 290); }

static void calibrate_adkey(void)
{
    tile(6);
    step_ms(1000);
    tap(62, 301);
    for (int s = 0; s < 6; s++)
        for (int c = 0; c < 3; c++) {
            g_adk_key = s;
            tap(145, 260);
            step_ms(2600);
            tap(85, 285);
            g_adk_key = 0;
            step_ms(50);
        }
    tap(62, 301);
    for (int i = 0; i < 4 && ui_current() != &page_menu; i++) back();
}

static void board_tap(int sq)
{
    int r = ck_row(sq), c = ck_col(sq);
    bool flip = (ui_current() == &page_checkers) && (g_pair.st == GP_PLAYING ? g_ck.my_colour : g_set.ai_colour) == CK_BLACK;
    if (flip) { r = 9 - r; c = 9 - c; }
    tap(4 + c * 28 + 14, 35 + r * 28 + 14);
}

int main(int argc, char **argv)
{
    if (argc > 1) g_out = argv[1];
    fr_air_init(&s_air, 5);
    fr_init(&s_ra, &s_air, 0x90E9A120, "Meshtastic a120", sim_uart_rx, NULL);
    fr_init(&s_rb, &s_air, 0x8FCF2EA0, "Meshtastic 2ea0", f_rx, NULL);
    g_radio = &s_ra;
    s_ra.serial_on = false; /* at first the radio's serial module is off */
    const comm_hooks_t h = {f_game, f_tx, NULL, NULL};
    comm_init(&s_fc, f_write, &h, 4242);
    comm_set_nick(&s_fc, "Тарас");
    ckpair_rules(&s_fr, &s_fk);
    s_ft[0] = &s_fr;
    gp_init(&s_fg, &s_fc, s_ft, 99);
    mtc_start(&s_fc.mt, 0);

    results_init();
    tin_init();
    adk_rt_init();
    mb_init();
    splash_draw();
    splash_countdown(2300);
    shot("splash");
    mode_open(MODE_CONFIG);
    saver_init(time_us_64());
    step_ms(500);

    /* configuration mode, nothing set up yet */
    shot("config_new_device");
    expect(ui_current() == &page_menu, "a new device starts in configuration mode");
    tile(11);
    shot("wiring");
    back();
    tile(10);
    step_ms(400);
    shot("link_no_radio");
    g_loop_wire = true;
    tap(120, 298);
    step_ms(60000);
    shot("link_loopback");
    g_loop_wire = false;
    tap(120, 298);
    step_ms(4000);
    shot("link_loopback_no_wire");
    back();

    /* mode button: unknown pin, found by pressing it */
    tab(1);
    expect(ui_current() == &page_chat, "touching the CHAT tab opens the chat");
    shot("chat_empty_no_radio");
    mode_press();
    expect(ui_current() == &page_games, "the button switches CHAT -> GAMES before its pin is saved");
    mode_press();
    expect(ui_current() == &page_menu, "GAMES -> CONFIG");
    tile(5);
    shot("button_search");
    mode_press();
    expect(ui_current() == &page_buttons && mbtn_last_pin() == 3, "its own page shows the press and stays open");
    step_ms(600);
    shot("button_found");
    uint32_t saves = g_saves;
    tap(120, 298);
    expect(g_set.btn_pin == 3 && g_saves == saves + 1, "SAVE stores the pin once");
    back();
    mode_press();
    expect(ui_current() == &page_chat, "CONFIG -> CHAT with the saved pin");
    g_wire[7] = SW_GND; step_ms(100); g_wire[7] = SW_OPEN; step_ms(100);
    expect(ui_current() == &page_chat, "other pins are ignored after saving");
    tab(0);

    /* radio appears */
    s_ra.serial_on = true;
    expect(wait_for(ready, 10000), "connects when the radio starts to answer");
    tile(9);
    step_ms(300);
    shot("comm_factory_radio");
    saves = g_saves;
    tap(240, 34 + 12);
    expect(ui_current() == &page_kbd, "tapping NICKNAME opens the keyboard");
    tap(28, 290);
    type(k_ua, "оленка");
    shot("kbd_nickname");
    kbd_ok();
    tap(240, 34 + 2 * 26 + 12);
    tap(88, 290);
    type(k_lat, "short");
    kbd_ok();
    shot("comm_phrase_too_short");
    tap(240, 34 + 2 * 26 + 12);
    tap(88, 290);
    type(k_lat, "a long secret");
    kbd_ok();
    step_ms(300);
    shot("comm_edited");
    expect(g_saves == saves, "editing writes nothing to flash");
    tap(226, 300);
    expect(g_saves == saves + 1 && !strcmp(g_set.nick, "Оленка"), "SAVE + WRITE stores the settings once");
    step_ms(2500);
    shot("comm_writing");
    expect(wait_for(applied, 60000) && g_comm.mt.apply == MTC_AP_OK, "the radio has the settings, read back");
    step_ms(500);
    shot("comm_written");
    tap(240, 34 + 6 * 26 + 12);
    tap(152, 290);
    type(k_num, "18:05");
    kbd_ok();
    step_ms(100);
    char t[6];
    mb_time_text(comm_unix(&g_comm, mb_ms()), t);
    expect(!strcmp(t, "18:05"), "clock set by hand");
    back();
    shot("config_ready");
    tile(10);
    step_ms(400);
    shot("link_connected");
    back();

    /* chat */
    tab(1);
    step_ms(500);
    tap(286, 300);
    type(k_ua, "привіт усім");
    shot("kbd_chat");
    kbd_ok();
    expect(ui_current() == &page_chat && g_comm.chat.last == 1, "message queued");
    wait_for(sent, 60000);
    step_ms(300);
    expect(chat_get(&s_fc.chat, 1) && !strcmp(chat_get(&s_fc.chat, s_fc.chat.last)->text, "привіт усім"),
           "the friend got it");
    comm_chat(&s_fc, 0x90E9A120, "Привіт, Оленко! Як справи? Ми зараз у сховищі, зв'язку немає, але радіо працює.", mb_ms());
    wait_for(sent, 60000);
    step_ms(500);
    shot("chat");
    expect(chat_get(&g_comm.chat, 2)->direct, "addressed message marked");
    tap(150, 36 + 2 * 16 + 8);
    step_ms(50);
    tap(286, 300);
    shot("kbd_chat_direct");
    tap(20, 136 + 22);
    mode_press(); /* leaving with the button keeps the draft */
    expect(ui_current() == &page_games, "mode button works inside the keyboard");
    tab(1);
    tap(286, 300);
    expect(!strcmp(kbd_text(), "й"), "the draft survives");
    back();
    for (int i = 0; i < 14; i++) {
        char m[128];
#ifdef MB_LANG_UK /* what people type follows the screen language, as the text audit expects */
        snprintf(m, sizeof(m), i % 3 ? "Повідомлення номер %d" : "повідомлення %d для всіх у цьому каналі, досить довге для переносу", i);
#else
        snprintf(m, sizeof(m), i % 3 ? "Повідомлення номер %d" : "message %d for everyone on this channel, long enough to wrap", i);
#endif
        comm_chat(&s_fc, i % 3 ? 0x90E9A120 : MTC_BROADCAST, m, mb_ms());
        wait_for(sent, 60000);
    }
    step_ms(300);
    shot("chat_many");
    tap(458, 74);
    shot("chat_scrolled");
    tap(458, 234);
    s_air.loss_pct = 100;
    comm_chat(&g_comm, 0x8FCF2EA0, "ніхто не чує", mb_ms());
    step_ms(200000);
    s_air.loss_pct = 0;
    shot("chat_failed");
    expect(chat_get(&g_comm.chat, g_comm.chat.last)->status == CS_FAILED, "an undelivered message is marked");
    tap(428, 300);
    step_ms(300);
    shot("people");
    back();

    /* a notice in another mode */
    tab(0);
    comm_chat(&s_fc, MTC_BROADCAST, "Граємо в шашки?", mb_ms());
    for (int i = 0; i < 200 && !toast_active(); i++) step_ms(50);
    shot("notice");
    expect(toast_active() && g_comm.unread == 1, "a message in another mode gives a notice");
    step_ms(4500);
    shot("config_unread");

    /* games: the program */
    tab(2);
    step_ms(200);
    shot("games");
    tap(274, 36 + 68 + 30);
    step_ms(300);
    shot("checkers_solo");
    board_tap(31);
    shot("checkers_selected");
    board_tap(27);
    step_ms(1500);
    expect(checkers_solo_running(), "a move was made and the program answered");
    shot("checkers_solo_answer");
    back();

    /* AD KEY for SIGNAL RUN and for the keys in checkers */
    tab(0);
    calibrate_adkey();
    expect(adk_rt_ready(), "AD KEY calibrated (simulated levels)");
    tab(2);
    expect(ui_current() == &page_checkers, "GAMES returns to the game that is going on");
    key(3);                    /* DOWN: first piece */
    key(4);                    /* FIRE: choose it */
    shot("checkers_keys");
    static ck_list_t l;
    key(4);                    /* FIRE: move */
    step_ms(1500);
    back();
    tap(409, 36 + 30);
    step_ms(200);
    expect(ui_current() == &page_game, "SIGNAL RUN opens from the games menu");
    shot("signal_run_title");
    key(5);
    expect(page_game_state()->st == GS_PLAY, "an AD key starts it");
    step_ms(1500);
    shot("signal_run");
    back();
    expect(ui_current() == &page_games, "BACK returns to the games menu");

    /* paired: the friend invites */
    gp_invite(&s_fg, 0x90E9A120, MBG_CHECKERS100, mb_ms());
    for (int i = 0; i < 400 && !gp_invites(&g_pair); i++) step_ms(50);
    step_ms(300);
    shot("games_invitation");
    expect(gp_invites(&g_pair) == 1, "the invitation appears");
    tap(324, 216);
    expect(wait_for(seated, 60000) && g_pair.st == GP_CHOOSING, "accepted, seat confirmed");
    step_ms(300);
    shot("pair_choose_colour");
    tap(385, 320 - 6 - 80 + 18);
    expect(g_pair.st == GP_PLAYING && g_ck.my_colour == CK_BLACK && my_turn(), "black chosen, the guest goes first");
    expect(wait_for(playing, 60000), "the friend's board started");
    shot("pair_start");
    s_friend_plays = true;
    ck_moves(&g_ck.g.b, &l);
    board_tap(l.m[0].path[0]);
    board_tap(ck_end(&l.m[0]));
    expect(g_pair.ply == 1, "move made by touch");
    step_ms(200);
    shot("pair_sending");
    wait_for(my_turn, 120000);
    step_ms(200);
    shot("pair_my_turn");
    expect(g_pair.ply == 2 && !memcmp(&g_ck.g.b, &s_fk.g.b, sizeof(ck_board_t)), "boards agree after the answer");
    /* the rest of the game by touch; captures may need several taps */
    int guard = 0;
    while (g_pair.st == GP_PLAYING && guard++ < 400) {
        ck_moves(&g_ck.g.b, &l);
        ck_move_t m = l.m[(unsigned)guard % (unsigned)l.n];
        uint16_t ply = g_pair.ply;
        board_tap(m.path[0]);
        board_tap(ck_end(&m));
        for (int k = 1; k < m.n && g_pair.ply == ply && g_pair.st == GP_PLAYING; k++) board_tap(m.path[k]);
        if (guard == 25) { step_ms(100); shot("pair_middle"); }
        wait_for(my_turn, 300000);
    }
    step_ms(300);
    expect(g_pair.st == GP_OVER && g_pair.reason == MBR_FINISHED, "paired game played to the end by touch");
    expect(g_ck.g.result == s_fk.g.result && g_ck.g.result != CK_ONGOING, "both sides have the same result");
    printf("      %s after %u moves\n", ck_result_name(g_ck.g.result), g_pair.ply);
    shot("pair_over");
    tap(385, 320 - 6 - 40 + 18);
    expect(ui_current() == &page_games && g_pair.st == GP_IDLE, "CLOSE");

    /* paired: we invite everyone, then give up */
    tap(409, 36 + 68 + 30);
    step_ms(200);
    shot("people_invite");
    tap(90, 300);
    step_ms(200);
    shot("pair_waiting");
    for (int i = 0; i < 400 && !gp_invites(&s_fg); i++) step_ms(50);
    gp_accept(&s_fg, 0, mb_ms());
    wait_for(seated, 60000);
    for (int i = 0; i < 400 && s_fg.st != GP_CHOOSING; i++) step_ms(50);
    gp_start(&s_fg, CK_WHITE, mb_ms());
    expect(wait_for(playing, 60000) && g_ck.my_colour == CK_BLACK, "the friend took white");
    step_ms(200);
    tap(385, 320 - 6 - 40 + 18);
    shot("pair_give_up");
    tap(385, 320 - 6 - 80 + 18);
    step_ms(60000);
    expect(g_pair.st == GP_OVER && s_fg.st == GP_OVER && s_fg.by_peer, "giving up ends the game on both sides");
    shot("pair_gave_up");
    tap(385, 320 - 6 - 40 + 18);

    /* shared test pages return to configuration mode */
    tab(0);
    for (int i = 0; i < 9; i++) {
        tile(i);
        step_ms(100);
        expect(ui_current() != &page_menu, "tile opens its page");
        back();
        expect(ui_current() == &page_menu, "and BACK returns");
    }
    shot("config_last");
    step_ms(130000);
    expect(saver_active(), "screensaver in configuration mode");
    comm_chat(&s_fc, 0x90E9A120, "ти тут?", mb_ms());
    for (int i = 0; i < 400 && saver_active(); i++) step_ms(50);
    expect(!saver_active(), "a message wakes the screen");
    printf("%d checks passed, %d screenshots\n", g_ok, g_shot);
    return sim_audit_report() ? 1 : 0;
}
