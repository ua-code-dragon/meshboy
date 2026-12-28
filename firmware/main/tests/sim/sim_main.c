/*
 * Host UI simulation of the main firmware: the real pages, services and main
 * loop with a simulated display, touch, AD KEY, buttons and radio, and a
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
#include "config.h"
#include "hal/buttons.h"
#include "pico/time.h"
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
static dtpair_t s_fd;
static gp_rules_t s_fr, s_fdr;
static const gp_rules_t *s_ft[3];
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

static void (*s_on_step)(void); /* docs_screens.c records its animations here */
static void step_ms(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_sim_time_us += 5000;
        fr_tick(&s_air, mb_ms());
        friend_step(mb_ms());
        if (g_timer) g_timer->callback(g_timer);
        app_step(time_us_64());
        if (s_on_step) s_on_step();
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
static void btn(int pin) { g_wire[pin] = SW_GND; step_ms(100); g_wire[pin] = SW_OPEN; step_ms(100); }
static void mode_press(void) { btn(CFG_BTN_MODE); }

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
static bool dt_my_turn(void) { return g_pair.st == GP_PLAYING && !g_pair.move_open && g_dt.g.side == g_dt.my_colour; }
static bool dt_friend_turn(void) { return s_fg.st == GP_PLAYING && !s_fg.move_open && s_fd.g.side == s_fd.my_colour; }
static bool dt_over(void) { return g_pair.st == GP_OVER && s_fg.st == GP_OVER; }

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

/* KEY SETUP, from its first screen to the saved keys */
static void change(int f) { tap(405, 56 + f * 29 + 13); }
static void key_setup(void)
{
    static const uint8_t k_default[KF_COUNT] = {1, 2, 3, 4, 5, KI_A, KI_B}, k_all[KF_COUNT] = {5, 1, 2, 4, 3, KI_A, KI_B};
    uint32_t saves = g_saves;
    expect(!memcmp(keys_map()->in, k_default, KF_COUNT), "LEFT K1, UP K2, DOWN K3, RIGHT K4, ENTER K5, FIRE A, BOMB B");
    shot("keys");
    key(3);
    shot("keys_info");
    btn(CFG_BTN_B);
    expect(ui_current() == &page_keys, "B only shows its function here");
    change(KF_ENTER);
    shot("keys_change");
    btn(CFG_BTN_A);
    shot("keys_moved");
    expect(!memcmp(keys_map()->in, k_default, KF_COUNT) && g_saves == saves, "nothing changes before SAVE");
    tap(299, 300);             /* CANCEL */
    expect(ui_current() == &page_games && !memcmp(keys_map()->in, k_default, KF_COUNT), "CANCEL keeps the old keys");
    key(5);
    change(KF_ENTER);
    btn(CFG_BTN_A);
    tap(417, 300);             /* SAVE */
    expect(ui_current() == &page_games && g_saves == saves + 1, "SAVE stores the keys once");
    expect(keys_map()->in[KF_ENTER] == KI_A && keys_map()->in[KF_FIRE] == 5, "a button is ENTER, its AD key is FIRE");
    btn(CFG_BTN_A);
    expect(ui_current() == &page_keys, "the button works as ENTER");
    tap(61, 300);              /* ASSIGN ALL, only the five AD keys, no button is fitted */
    key(5);
    shot("keys_all");
    key(5);
    shot("keys_taken");
    key(1); key(2); key(4); key(3);
    tap(417, 300);
    expect(!memcmp(keys_map()->in, k_all, KF_COUNT), "ASSIGN ALL may be saved after the AD keys");
    key(3);                    /* now ENTER */
    tap(179, 300);             /* DEFAULTS */
    shot("keys_defaults");
    tap(417, 300);
    expect(!memcmp(keys_map()->in, k_default, KF_COUNT) && keys_map_saved(), "DEFAULTS");
}

/* the list of games: SIGNAL RUN, BRICK BREAKER, CHECKERS, DOTS; the last button of the row or the one before */
enum { G_SIGNAL, G_BRICKS, G_CHECKERS, G_DOTS };
static void play_tap(int g) { tap(g < G_CHECKERS ? 409 : 274, 34 + g * 41 + 19); }
static void friend_tap(int g) { tap(409, 34 + g * 41 + 19); }

/* SIGNAL RUN: a shot or a bomb was just made. Counts the time until the next
 * one, because in some caves it hits something at once and is gone. */
static bool fired(void) { return page_game_state()->fire_cd > 0; }
static bool bombed(void) { return page_game_state()->bomb_cd > 0; }
static bool key_makes(int k, bool (*what)(void))
{
    bool seen = false;
    for (int i = 0; i < 15; i++) {
        g_adk_key = i < 10 ? k : 0;
        step_ms(20);
        seen |= what();
    }
    return seen;
}

/* ---- brick breaker */
extern uint8_t g_fb[LCD_H][LCD_W][3];
/* What was drawn bit by bit is the same picture as one drawn at once. No
 * finger may be on the screen: the page forgets it when it is drawn again. */
static bool same_picture(void)
{
    static uint8_t was[LCD_H][LCD_W][3];
    memcpy(was, g_fb, sizeof(was));
    ui_redraw();
    return !memcmp(was, g_fb, sizeof(was));
}

/* where the lowest ball that comes down will meet the platform; a little off its middle, not always the same */
static int landing(const br_t *g)
{
    const br_ball_t *b = NULL;
    for (int i = 0; i < BR_BALLS; i++)
        if (g->ball[i].on && (!b || (g->ball[i].vy > 0 && (b->vy < 0 || g->ball[i].y > b->y)))) b = &g->ball[i];
    if (!b) return BR_W / 2;
    int x = b->x / 256 + BR_BALL / 2;
    if (b->vy > 0) x += (int)((int64_t)b->vx * (BR_PAD_Y - BR_BALL - b->y / 256) / b->vy);
    while (x < 0 || x > BR_W) x = x < 0 ? -x : 2 * BR_W - x;
    return x + (int)(g->frame / 150 % 7) * 7 - 21;
}

/* Plays until the state changes, and compares the picture now and then. */
static bool s_pictures_ok = true;
static int s_pictures;
static void bricks_play(bool keys, uint32_t ms)
{
    br_t *g = bricks_state();
    for (uint32_t t = 0; t < ms && g->st == BRS_PLAY; t += 20) {
        int x = landing(g), middle = g->pad_x + g->pad_w / 2;
        if (keys) g_adk_key = x > middle + 6 ? 4 : x < middle - 6 ? 1 : 0;
        else press_at(x < 2 ? 2 : x > 477 ? 477 : x, 250);
        step_ms(20);
        if (t % 740 == 0 && t && !toast_active()) {
            g_touch_down = false;
            step_ms(60);
            if (g->st != BRS_PLAY) break;
            s_pictures_ok &= same_picture();
            s_pictures++;
        }
    }
    g_adk_key = 0;
    g_touch_down = false;
    step_ms(60);               /* the finger is seen to be gone */
}

static void bricks_by_touch(void)
{
    br_t *g = bricks_state();
    play_tap(G_BRICKS);
    step_ms(100);
    expect(ui_current() == &page_bricks && g->st == BRS_TITLE, "BRICK BREAKER opens from the games menu");
    shot("bricks_title_no_keys");
    tap(83, 32 + 263);
    expect(g->st == BRS_READY && g->left > 20, "PLAY: the bricks are there, the ball waits");
    shot("bricks_ready");
    int x0 = g->pad_x;
    press_at(400, 250);
    step_ms(500);
    expect(g->st == BRS_READY && g->pad_x > x0 + 100, "the platform follows the finger");
    press_at(300, 250);
    step_ms(200);
    g_touch_down = false;
    step_ms(100);
    expect(g->st == BRS_PLAY, "letting go launches the ball");
    bricks_play(false, 8000);
    expect(g->st == BRS_PLAY && g->score > 0, "bricks break");
    shot("bricks");
    tap(400, 15);
    expect(g->st == BRS_PAUSED, "a tap on the score pauses");
    shot("bricks_paused");
    expect(same_picture(), "the picture of the pause");
    uint32_t score = g->score;
    step_ms(5000);
    expect(g->score == score && g->st == BRS_PAUSED, "nothing moves");
    tap(240, 200);
    expect(g->st == BRS_PLAY, "a tap goes on");
    int n = br_balls(g);       /* both bonuses right above the platform */
    g->fall[0] = (br_fall_t){BRB_MULTI, (int16_t)(g->pad_x + 2), BR_PAD_Y - 40};
    g->fall[1] = (br_fall_t){BRB_WIDE, (int16_t)(g->pad_x + 34), BR_PAD_Y - 60};
    step_ms(100);
    shot("bricks_bonuses");
    step_ms(600);
    expect(br_balls(g) == n + 2 && g->pad_w == BR_PAD_WIDE, "two more balls and a wide platform");
    bricks_play(false, 1000);
    shot("bricks_balls");
    bricks_play(false, 900000);
    expect(g->st == BRS_CLEAR && g->stage == 1 && !g->left, "stage 1 played to the end by touch");
    step_ms(100);
    shot("bricks_clear");
    step_ms(2000);
    expect(g->st == BRS_READY && g->stage == 2 && g->left > 20, "stage 2 follows");
    shot("bricks_stage2");
    tap(240, 250);
    press_at(20, 250);         /* the ball is lost with a finger on the screen */
    for (int i = 0; i < 3000 && g->st == BRS_PLAY; i++) {
        press_at(landing(g) > 240 ? 20 : 460, 250);
        step_ms(20);
    }
    int lives = g->lives;
    expect(g->st == BRS_READY && lives < BR_LIVES, "a life is lost with the last ball");
    g_touch_down = false;
    step_ms(200);
    expect(g->st == BRS_READY, "lifting that finger does not launch the next one");
    expect(same_picture(), "the lost balls and bonuses are gone from the screen");
    back();
    expect(ui_current() == &page_games && !bricks_running() && g->hi >= score, "BACK ends the game");
}

static void bricks_by_keys(void)
{
    br_t *g = bricks_state();
    play_tap(G_BRICKS);
    shot("bricks_title");
    btn(CFG_BTN_B);
    expect(ui_current() == &page_games, "B leaves from the title");
    play_tap(G_BRICKS);
    key(5);
    expect(g->st == BRS_READY, "ENTER starts");
    key(5);
    expect(g->st == BRS_PLAY, "ENTER launches the ball");
    bricks_play(true, 6000);
    expect(g->st == BRS_PLAY && g->score > 0, "played with LEFT and RIGHT");
    key(5);
    expect(g->st == BRS_PAUSED, "ENTER pauses");
    btn(CFG_BTN_A);
    expect(g->st == BRS_PLAY, "A goes on");
    btn(CFG_BTN_B);
    expect(g->st == BRS_PAUSED && ui_current() == &page_bricks, "B first pauses");
    key(5);
    uint32_t score = g->score;
    mode_press();              /* GAMES -> CONFIG -> CHAT -> GAMES */
    expect(ui_current() == &page_menu && g->st == BRS_PAUSED, "MODE in the middle of a game");
    step_ms(3000);
    mode_press();
    mode_press();
    expect(ui_current() == &page_bricks && g->st == BRS_PAUSED && g->score == score, "GAMES comes back to it");
    expect(same_picture(), "with the same picture");
    comm_chat(&s_fc, MTC_BROADCAST, "Хто грає?", mb_ms());
    for (int i = 0; i < 400 && !toast_active(); i++) step_ms(50);
    expect(toast_active(), "a message gives a notice here too");
    key(5);
    bricks_play(true, 3000);
    step_ms(2000);
    for (int i = 0; i < 5000 && g->st != BRS_OVER; i++) { /* away from the ball */
        if (g->st == BRS_READY || g->st == BRS_PAUSED) key(5);
        g->pad_x = g->ball[0].x / 256 > 240 ? 0 : BR_W - BR_PAD_W;
        step_ms(20);
    }
    step_ms(100);
    expect(!toast_active() && g->lives == 0, "three balls lost: the game is over");
    shot("bricks_over");
    expect(same_picture(), "the picture of the end");
    uint32_t hi = g->hi;
    step_ms(1000);
    key(5);
    expect(g->st == BRS_READY && g->score == 0 && g->hi == hi && g->lives == BR_LIVES, "ENTER starts the next game");
    btn(CFG_BTN_B);
    expect(g->st == BRS_READY, "B does nothing before the ball is launched");
    back();
    expect(ui_current() == &page_games && !bricks_running(), "BACK ends the game");
    tab(0);
    tab(2);
    expect(ui_current() == &page_checkers, "and GAMES goes to the checkers that wait, not to it");
    back();
    expect(s_pictures > 20 && s_pictures_ok, "partial and full drawing gave the same picture all the time");
    printf("      %d pictures compared\n", s_pictures);
}

static void dot_tap(int x, int y) { tap(8 + x * 23 + 11, 38 + y * 23 + 11); }
/* the friend's move in dots, then until it is our turn again */
static void friend_dot(int x, int y)
{
    expect(wait_for(dt_friend_turn, 120000) && dtpair_play(&s_fd, &s_fg, y * DT_N + x, mb_ms()), "the friend moves");
    wait_for(dt_my_turn, 120000);
}

static void board_tap(int sq)
{
    int r = ck_row(sq), c = ck_col(sq);
    bool flip = (ui_current() == &page_checkers) && (g_pair.st == GP_PLAYING ? g_ck.my_colour : g_set.ai_colour) == CK_BLACK;
    if (flip) { r = 9 - r; c = 9 - c; }
    tap(4 + c * 28 + 14, 35 + r * 28 + 14);
}

/* both radios, the friend and the services of the firmware */
static void sim_begin(const char *friend_nick)
{
    fr_air_init(&s_air, 5);
    fr_init(&s_ra, &s_air, 0x90E9A120, "Meshtastic a120", sim_uart_rx, NULL);
    fr_init(&s_rb, &s_air, 0x8FCF2EA0, "Meshtastic 2ea0", f_rx, NULL);
    g_radio = &s_ra;
    s_ra.serial_on = false; /* at first the radio's serial module is off */
    const comm_hooks_t h = {f_game, f_tx, NULL, NULL};
    comm_init(&s_fc, f_write, &h, 4242);
    comm_set_nick(&s_fc, friend_nick);
    ckpair_rules(&s_fr, &s_fk);
    dtpair_rules(&s_fdr, &s_fd);
    s_ft[0] = &s_fr;
    s_ft[1] = &s_fdr;
    gp_init(&s_fg, &s_fc, s_ft, 99);
    mtc_start(&s_fc.mt, 0);

    results_init();
    tin_init();
    adk_rt_init();
    mb_init();
}

int main(int argc, char **argv)
{
    if (argc > 1) g_out = argv[1];
    sim_begin("Тарас");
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

    /* the three buttons */
    tab(1);
    expect(ui_current() == &page_chat, "touching the CHAT tab opens the chat");
    shot("chat_empty_no_radio");
    mode_press();
    expect(ui_current() == &page_games, "MODE switches CHAT -> GAMES");
    mode_press();
    expect(ui_current() == &page_menu, "GAMES -> CONFIG");
    g_wire[CFG_BTN_MODE] = SW_GND; step_ms(15); g_wire[CFG_BTN_MODE] = SW_OPEN; step_ms(100);
    expect(ui_current() == &page_menu, "a 15 ms spike is no press");
    g_wire[CFG_BTN_MODE] = SW_GND;
    for (int i = 0; i < 40; i++) { /* the main loop is busy for 200 ms; the timer is not */
        if (i == 20) g_wire[CFG_BTN_MODE] = SW_OPEN;
        g_sim_time_us += 5000;
        g_timer->callback(g_timer);
    }
    step_ms(5);
    expect(ui_current() == &page_chat, "a press during a long redraw is not lost");
    g_wire[2] = SW_GND; step_ms(100); g_wire[2] = SW_OPEN; step_ms(100);
    expect(ui_current() == &page_chat, "other pins do nothing");
    tab(0);
    tile(5);
    shot("buttons");
    tap(360, 298);
    expect(results_get(T_DIGITAL_BTN)->st == TS_NOT_RUN, "no pass before every button was pressed");
    shot("buttons_press_first");
    g_wire[2] = SW_GND;
    step_ms(200);
    shot("buttons_wrong_contact");
    g_wire[2] = SW_OPEN;
    btn(CFG_BTN_A);
    btn(CFG_BTN_B);
    g_wire[CFG_BTN_MODE] = SW_GND;
    step_ms(100);
    shot("buttons_pressed");
    g_wire[CFG_BTN_MODE] = SW_OPEN;
    step_ms(100);
    expect(ui_current() == &page_buttons, "on this page the buttons only count");
    tap(360, 298);
    expect(results_get(T_DIGITAL_BTN)->st == TS_PASS, "ALL THREE WORK is noted in the results");
    shot("buttons_passed");
    back();
    tile(2);
    btn(CFG_BTN_B);
    expect(ui_current() == &page_touch, "B does nothing on a test page");
    back();
    tile(9);
    btn(CFG_BTN_B);
    expect(ui_current() == &page_menu, "B is BACK in the communicator settings");
    uint32_t saves;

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
    btn(CFG_BTN_A);
    expect(ui_current() == &page_kbd, "A opens the text entry in the chat");
    type(k_ua, "привіт");
    btn(CFG_BTN_B);
    expect(ui_current() == &page_chat && g_comm.chat.last == 0, "B goes back, nothing is sent");
    btn(CFG_BTN_A);
    expect(!strcmp(kbd_text(), "привіт"), "the draft is still there");
    type(k_ua, " усім");
    shot("kbd_chat");
    btn(CFG_BTN_A);
    expect(ui_current() == &page_chat && g_comm.chat.last == 1, "A sends it: message queued");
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
    bricks_by_touch();
    play_tap(G_CHECKERS);
    step_ms(300);
    shot("checkers_solo");
    board_tap(31);
    shot("checkers_selected");
    board_tap(27);
    step_ms(1500);
    expect(checkers_solo_running(), "a move was made and the program answered");
    shot("checkers_solo_answer");
    uint32_t saved = g_saves;
    expect(!g_set.board_dark, "the board is light at first");
    tap(229, 15);
    expect(g_set.board_dark && g_saves == saved + 1 && ui_current() == &page_checkers, "LIGHT in the header: now DARK, and saved");
    shot("checkers_dark");
    tap(229, 15);
    expect(!g_set.board_dark && g_saves == saved + 2 && checkers_solo_running(), "and back, the game goes on");
    mb_settings_t rec;
    uint8_t level = g_set.ai_level;
    g_set.ai_level = 2; /* a setting that is not saved */
    tap(229, 15);
    expect(persist_load(PERSIST_SLOT_MESHBOY, MBS_MAGIC, MBS_VERSION, &rec, sizeof(rec), NULL) == PERSIST_OK &&
               rec.board_dark == 1 && rec.ai_level != 2, "only the board colour goes to flash");
    g_set.ai_level = level;
    tap(229, 15);
    back();

    /* AD KEY for SIGNAL RUN and for the keys in checkers */
    tab(0);
    calibrate_adkey();
    expect(adk_rt_ready(), "AD KEY calibrated (simulated levels)");
    tab(2);
    expect(ui_current() == &page_checkers, "GAMES returns to the game that is going on");
    key(3);                    /* DOWN: shows the first piece that can move */
    key(4);                    /* RIGHT, LEFT, then ENTER: choose it */
    key(1);
    key(5);
    shot("checkers_keys");
    static ck_list_t l;
    btn(CFG_BTN_B);
    expect(ui_current() == &page_checkers, "B first drops the chosen piece");
    btn(CFG_BTN_B);
    expect(ui_current() == &page_games && checkers_solo_running(), "then it leaves; the game stays");
    mode_open(MODE_GAMES);
    btn(CFG_BTN_A);            /* A is ENTER here: shows a piece, chooses it, moves */
    btn(CFG_BTN_A);
    btn(CFG_BTN_A);
    shot("checkers_buttons");
    step_ms(1500);
    key(5); key(5); key(5);    /* the same with K5 alone */
    step_ms(1500);
    shot("checkers_enter");
    back();

    /* the list of games with the keys */
    key(2);                    /* the first press shows the frame: PLAY of SIGNAL RUN */
    shot("games_keys");
    key(3); key(3); key(3);    /* DOWN: DOTS, with a friend */
    key(1); key(4); key(4);    /* LEFT: with the program, RIGHT: back, RIGHT: KEY SETUP */
    key(5);
    expect(ui_current() == &page_keys, "ENTER opens the chosen button: KEY SETUP");
    key_setup();
    expect(ui_current() == &page_games, "the key setup returns to the list of games");
    key(2); key(2); key(2); key(2);
    key(5);
    expect(ui_current() == &page_game, "UP and ENTER open SIGNAL RUN");
    btn(CFG_BTN_B);
    play_tap(G_SIGNAL);
    step_ms(200);
    expect(ui_current() == &page_game, "SIGNAL RUN opens from the games menu");
    shot("signal_run_title");
    key(5);
    expect(page_game_state()->st == GS_PLAY, "an AD key starts it");
    step_ms(1500);
    shot("signal_run");
    key(5);
    expect(page_game_state()->st == GS_PAUSED, "K5 pauses");
    shot("signal_run_paused");
    key(5);
    expect(page_game_state()->st == GS_PLAY, "and goes on");
    page_game_state()->autofire = false;
    page_game_state()->invulnerable = true;
    step_ms(1500);
    expect(!fired() && key_makes(4, fired), "K4, RIGHT, also fires");
    expect(!bombed() && key_makes(1, bombed), "K1, LEFT, also drops a bomb");
    back();
    play_tap(G_SIGNAL);
    btn(CFG_BTN_B);
    expect(ui_current() == &page_games, "B leaves from the title of SIGNAL RUN");
    play_tap(G_SIGNAL);
    page_game_state()->autofire = false;
    page_game_state()->invulnerable = true;
    btn(CFG_BTN_A);
    expect(page_game_state()->st == GS_PLAY, "A starts SIGNAL RUN");
    step_ms(1500);
    int y0 = page_game_state()->ship_y;
    g_adk_key = 2;             /* UP and FIRE together */
    g_wire[CFG_BTN_A] = SW_GND;
    step_ms(300);
    expect(page_game_state()->ship_y < y0 && fired(),
           "A fires while an AD key steers");
    g_adk_key = 0;
    g_wire[CFG_BTN_A] = SW_OPEN;
    g_wire[CFG_BTN_B] = SW_GND;
    step_ms(100);
    expect(bombed(), "B drops a bomb");
    g_wire[CFG_BTN_B] = SW_OPEN;
    step_ms(100);
    page_game_state()->autofire = true;
    page_game_state()->invulnerable = false;
    back();
    expect(ui_current() == &page_games, "BACK returns to the games menu");
    bricks_by_keys();

    /* paired: the friend invites */
    gp_invite(&s_fg, 0x90E9A120, MBG_CHECKERS100, mb_ms());
    for (int i = 0; i < 400 && !gp_invites(&g_pair); i++) step_ms(50);
    step_ms(300);
    shot("games_invitation");
    expect(gp_invites(&g_pair) == 1, "the invitation appears");
    tap(324, 244);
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
    friend_tap(G_CHECKERS);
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

    /* dots with the program: tap twice, the AD keys */
    s_friend_plays = false;
    play_tap(G_DOTS);
    step_ms(300);
    expect(ui_current() == &page_dots, "DOTS opens from the games menu");
    shot("dots_solo");
    dot_tap(4, 4);
    expect(!dots_solo_running(), "the first tap only chooses the point");
    shot("dots_selected");
    dot_tap(4, 4);
    expect(dots_solo_running(), "the second tap puts the dot");
    step_ms(1500);
    key(5);                    /* ENTER: the choice starts at the program's dot */
    key(2); key(1); key(1);    /* UP, LEFT, LEFT */
    key(3); key(4);            /* DOWN, RIGHT: one to the left of the dot */
    shot("dots_keys");
    btn(CFG_BTN_A);            /* A: FIRE */
    step_ms(1500);
    shot("dots_solo_answer");
    tap(229, 15);
    expect(g_set.board_dark && dots_solo_running(), "the paper of dots changes too");
    shot("dots_dark");
    tap(229, 15);
    back();
    tab(0);
    tab(2);
    expect(ui_current() == &page_dots, "GAMES returns to the game of dots that is going on");
    back();

    /* dots with the friend: a capture, then both pass */
    gp_invite(&s_fg, 0x90E9A120, MBG_DOTS, mb_ms());
    for (int i = 0; i < 400 && !gp_invites(&g_pair); i++) step_ms(50);
    step_ms(300);
    shot("dots_invitation");
    tap(324, 244);
    expect(wait_for(seated, 60000) && g_pair.st == GP_CHOOSING && ui_current() == &page_dots,
           "a dots invitation opens the dots page");
    tap(385, 320 - 6 - 120 + 18);
    expect(g_pair.st == GP_PLAYING && g_dt.my_colour == DT_SIDE_RED && dt_my_turn(), "red chosen, the guest goes first");
    expect(wait_for(playing, 60000), "the friend's board started");
    dot_tap(3, 3); dot_tap(3, 3);
    friend_dot(3, 4);
    dot_tap(2, 4); dot_tap(2, 4);
    friend_dot(9, 9);
    dot_tap(4, 4); dot_tap(4, 4);
    friend_dot(9, 10);
    dot_tap(3, 5); dot_tap(3, 5);
    wait_for(dt_friend_turn, 120000);
    step_ms(300);
    shot("dots_pair_capture");
    expect(g_dt.g.score[DT_SIDE_RED] == 1 && s_fd.g.score[DT_SIDE_RED] == 1 &&
           !memcmp(g_dt.g.p, s_fd.g.p, DT_PTS), "the closed diamond captures, on both boards");
    friend_dot(10, 10);
    tap(385, 320 - 6 - 120 + 18); /* PASS */
    expect(g_dt.g.passes == 1, "PASS");
    expect(wait_for(dt_friend_turn, 120000) && dtpair_play(&s_fd, &s_fg, DT_PASS, mb_ms()), "the friend passes too");
    expect(wait_for(dt_over, 120000) && g_pair.reason == MBR_FINISHED, "two passes end the game");
    expect(g_dt.g.result == DT_RED_WINS && s_fd.g.result == DT_RED_WINS, "both sides have the same result");
    step_ms(300);
    shot("dots_pair_over");
    tap(385, 320 - 6 - 40 + 18);
    expect(ui_current() == &page_games && g_pair.st == GP_IDLE, "CLOSE");

    /* checkers with K5 alone: four men captured in a circle, back to the start */
    ck_game_init(&g_ck.g, CK_WHITE);
    memset(g_ck.g.b.sq, CK_EMPTY, CK_SQ);
    g_ck.g.b.sq[ck_square(6, 3)] = CK_WM;
    g_ck.g.b.sq[ck_square(5, 2)] = g_ck.g.b.sq[ck_square(3, 2)] = g_ck.g.b.sq[ck_square(3, 4)] =
        g_ck.g.b.sq[ck_square(5, 4)] = g_ck.g.b.sq[ck_square(0, 9)] = CK_BM;
    g_ck.g.b.sq[ck_square(9, 4)] = CK_WK; /* two kings out of the way, for the picture */
    g_ck.g.b.sq[ck_square(9, 0)] = CK_BK;
    g_ck.my_colour = CK_WHITE;
    g_ck.started = true;
    g_ck.last.n = 0;
    g_pair.st = GP_PLAYING;
    g_pair.move_open = false;
    checkers_open_pair();
    key(5);                    /* shows the piece */
    key(5);                    /* chooses it */
    shot("checkers_circle");
    key(4); key(1);            /* there and back */
    key(5);                    /* the first square of the way */
    expect(g_ck.g.b.sq[ck_square(5, 2)] == CK_BM && g_ck.g.b.side == CK_WHITE, "a circle is chosen square by square");
    shot("checkers_circle_way");
    key(5);                    /* the end: where it started */
    int men = 0;
    for (int i = 0; i < CK_SQ; i++) men += g_ck.g.b.sq[i] == CK_BM;
    expect(men == 1 && g_ck.g.b.sq[ck_square(6, 3)] == CK_WM && g_ck.g.b.side == CK_BLACK, "and played with the keys");
    g_pair.st = GP_IDLE;
    g_pair.move_open = false;
    g_ck.started = false;
    back();
    expect(ui_current() == &page_games, "back in the list of games");

    /* a blue area, for the picture */
    static const int blue[][2] = {{5, 2}, {4, 3}, {6, 3}, {4, 4}, {7, 4}, {5, 5}, {6, 5}}, red[][2] = {{5, 3}, {5, 4}, {6, 4}};
    for (int i = 0; i < 7; i++) {
        g_dt.g.side = DT_SIDE_RED;
        if (i < 3) dt_play(&g_dt.g, red[i][1] * DT_N + red[i][0]);
        g_dt.g.side = DT_SIDE_BLUE;
        dt_play(&g_dt.g, blue[i][1] * DT_N + blue[i][0]);
    }
    g_dt.started = true;
    g_pair.st = GP_PLAYING;
    dots_open_pair();
    shot("dots_blue_area");
    tap(229, 15);
    shot("dots_blue_area_dark");
    tap(229, 15);
    g_pair.st = GP_IDLE;
    g_dt.started = false;
    back();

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
    step_ms(130000);
    expect(saver_active(), "screensaver again");
    mode_press();
    expect(!saver_active() && ui_current() == &page_menu, "a button only wakes the screen");
    printf("%d checks passed, %d screenshots\n", g_ok, g_shot);
    return sim_audit_report() ? 1 : 0;
}
