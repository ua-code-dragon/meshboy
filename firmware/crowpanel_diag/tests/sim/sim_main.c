/*
 * Host UI simulation: runs the real UI/page/core code against a simulated
 * LCD framebuffer, simulated touch and a SIMULATED AD KEY signal, drives the
 * main flows end-to-end and dumps screenshots (PPM) to the output directory.
 * Nothing produced here is a physical measurement.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "core/results.h"
#include "pico/stdlib.h"
#include "ui/app.h"
#include "ui/page_adkey.h"
#include "ui/page_game.h"
#include "ui/page_touch.h"
#include "ui/touch_input.h"
#include "ui/ui.h"
#include "report.h"
#include "config.h"
#include "hal/outputs.h"
#include "hal/persist.h"
#include "ui/screensaver.h"
#include "ui/splash.h"

extern bool g_touch_down;
extern uint16_t g_touch_rx, g_touch_ry;
extern int g_adk_key;
extern uint32_t g_flash_writes;
void sim_dump_ppm(const char *path);
static const char *g_out = ".";
static int g_shot;

static void loop_once(void)
{
    app_step(time_us_64()); /* the firmware's own main-loop step */
}

static void step_ms(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_sim_time_us += 5000;
        loop_once();
    }
}

/* SIMULATED panel: true raw<->pixel relation equals the vendor calData */
static void press_at(int x, int y)
{
    g_touch_ry = (uint16_t)(x * 3590 / 480 + 192);
    g_touch_rx = (uint16_t)(y * 3362 / 320 + 335);
    g_touch_down = true;
}

static void tap_hold(int x, int y, uint32_t ms)
{
    press_at(x, y);
    step_ms(ms);
    g_touch_down = false;
    step_ms(80);
}

static void tap(int x, int y) { tap_hold(x, y, 120); }

static void shot(const char *name)
{
    char p[256];
    snprintf(p, sizeof(p), "%s/%02d_%s.ppm", g_out, g_shot++, name);
    sim_dump_ppm(p);
}

static void menu_item(int i)
{
    static const int xs[3] = {4, 163, 322}, ys[3] = {36, 124, 212};
    tap(xs[i % 3] + 77, ys[i / 3] + 42);
}

static void back(void) { tap(40, 15); }

static void adk_press(int key, uint32_t ms)
{
    g_adk_key = key;
    step_ms(ms);
    g_adk_key = 0;
    step_ms(150);
}

/* SIMULATED player: holds UP/DOWN (AD KEY 1/2) to stay mid-gap ahead */
static int game_bot_key(const game_t *g)
{
    if (g->st != GS_PLAY) return 0;
    int c0 = GM_SHIP_X / GM_CW, c1 = (GM_SHIP_X + GM_SHIP_W + 40) / GM_CW, cmax = 0, fmin = GM_H;
    for (int c = c0; c <= c1; c++) {
        if (game_ceil(g, c) > cmax) cmax = game_ceil(g, c);
        if (game_floor(g, c) < fmin) fmin = game_floor(g, c);
    }
    int target = (cmax + fmin) / 2 - GM_SHIP_H / 2;
    const gk_map_t *m = page_game_keymap();
    if (g->ship_y > target + 6) return m->key[GF_UP];
    if (g->ship_y < target - 6) return m->key[GF_DOWN];
    return 0;
}

static void expect(int cond, const char *what)
{
    printf("%s: %s\n", cond ? "OK  " : "FAIL", what);
    if (!cond) exit(1);
}

int main(int argc, char **argv)
{
    if (argc > 1) g_out = argv[1];
    results_init();
    tin_init();
    adk_rt_init();
    /* boot splash as drawn during the recovery window */
    splash_draw();
    splash_countdown(2300);
    shot("splash");
    ui_goto(&page_menu);
    saver_init(time_us_64());
    step_ms(100);
    shot("menu");

    /* 1 status */
    menu_item(0);
    step_ms(1100);
    shot("status_info");
    tap(433, 49);
    step_ms(100);
    shot("status_checks");
    back();

    /* 2 display */
    menu_item(1);
    shot("display_menu");
    tap(125, 90);
    for (int i = 0; i < 12; i++) {
        if (i == 5 || i == 9 || i == 10 || i == 11) shot(i == 5 ? "pattern_gray" : i == 9 ? "pattern_grid"
                                                         : i == 10 ? "pattern_edges" : "pattern_text");
        tap(400, 160);
    }
    shot("display_judge");
    for (int q = 0; q < 4; q++) tap(365, 40 + q * 46 + 19);
    tap(240, 293);
    expect(results_get(T_DISPLAY)->st == TS_PASS, "display judgement recorded PASS");
    tap(355, 90); /* update-rate test */
    step_ms(7000);
    shot("display_speed");
    tap(125, 284);
    expect(results_get(T_DISPLAY_SPEED)->st == TS_PASS, "update-rate operator judgement");
    back();

    /* 3 touch: calibrate with SIMULATED precise taps, confirm, save, verify */
    menu_item(2);
    shot("touch_menu");
    tap(239, 65);
    shot("touch_cal_target1");
    static const int pts[5][2] = {{40, 40}, {440, 40}, {40, 280}, {440, 280}, {240, 160}};
    for (int i = 0; i < 5; i++) tap_hold(pts[i][0], pts[i][1], 500);
    shot("touch_cal_confirm");
    tap(375, 235);
    shot("touch_cal_save");
    tap(140, 245);
    expect(tin_cal_state() == TIN_CAL_SAVED, "touch calibration saved");
    expect(results_get(T_TOUCH_CAL)->st == TS_PASS, "touch calibration PASS");
    tap(396, 65);
    static const int vp[9][2] = {{20, 20}, {240, 20}, {459, 20}, {20, 160}, {240, 160},
                                 {459, 160}, {20, 299}, {240, 299}, {459, 299}};
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 9; i++) tap_hold(vp[i][0] + (i % 3) * 2, vp[i][1], 300);
    shot("touch_verify_result");
    expect(results_get(T_TOUCH_VERIFY)->st == TS_PASS, "touch verify PASS on simulated panel");
    back();
    tap(82, 123); /* trace */
    press_at(100, 100);
    step_ms(50);
    for (int k = 0; k < 40; k++) { press_at(100 + k * 6, 100 + (k % 10) * 8); step_ms(10); }
    g_touch_down = false;
    step_ms(100);
    tap(200, 250);
    shot("touch_trace");
    tap(332, 15);
    back();
    back();

    /* 4 keyboard: type, switch layout, correct, enter */
    menu_item(3);
    tap(28, 136 + 3 * 44 + 22);     /* shift */
    tap(20, 136 + 2 * 44 + 22);     /* Ґ (UA row 3 first key, 11 keys x 43px) */
    tap(20, 136 + 2 * 44 + 22);     /* ґ */
    tap(244, 136 + 3 * 44 + 22);    /* space */
    tap(88, 136 + 3 * 44 + 22);     /* LAT */
    tap(24, 136 + 22);              /* q */
    tap(332, 136 + 3 * 44 + 22);    /* backspace */
    tap(448, 136 + 3 * 44 + 22);    /* enter */
    shot("keyboard");
    expect(strncmp(app_keyboard_text(), "\xD2\x90\xD2\x91 ", 5) == 0, "keyboard UTF-8 text Ґґ");
    expect(app_keyboard_mismatch() == 3, "keyboard mismatch index reported");
    back();

    /* 5 SD: no card -> BLOCKED */
    menu_item(4);
    tap(61, 54);
    shot("sd_no_card");
    expect(results_get(T_SD)->st == TS_BLOCKED, "SD without card is BLOCKED");
    back();

    /* 6 game: AD KEY not calibrated yet -> title explains, no start */
    menu_item(5);
    step_ms(100);
    shot("game_title_uncal");
    expect(ui_current() == &page_game, "menu tile 6 opens the game");
    expect(page_game_state()->st == GS_TITLE, "game waits on its title without AD KEY");
    back();

    /* 7 AD KEY: live, full guided calibration, save, validation */
    menu_item(6);
    step_ms(2500);
    shot("adkey_live_uncal");
    tap(62, 301);
    for (int s = 0; s < 6; s++) {
        for (int c = 0; c < 3; c++) {
            g_adk_key = s;
            tap(145, 260);      /* START while holding */
            step_ms(2600);
            if (s == 3 && c == 0) shot("adkey_capture_review");
            tap(85, 285);       /* ACCEPT */
            g_adk_key = 0;
            step_ms(50);
        }
    }
    shot("adkey_derived");
    expect(adk_rt_cal()->valid, "AD KEY classifier derived VALID from simulated clusters");
    uint32_t fw = g_flash_writes;
    tap(62, 301);
    expect(g_flash_writes == fw + 1, "AD KEY calibration saved only on explicit SAVE");
    tap(182, 301);
    shot("adkey_ccode");
    tap(420, 301);
    tap(420, 301);
    step_ms(1000);
    shot("adkey_live_cal");
    tap(182, 301); /* VALIDATE */
    int guard = 0;
    while (adkv_current_prompt(adk_rt_validation()) != ADK_NONE && guard++ < 200) {
        g_adk_key = adkv_current_prompt(adk_rt_validation());
        step_ms(250);
        g_adk_key = 0;
        step_ms(250);
    }
    shot("adkey_validate_handsoff");
    step_ms(31000);
    shot("adkey_validation_result");
    expect(results_get(T_ADKEY_VALID)->st == TS_PASS, "AD KEY validation PASS (100 prompts)");
    tap(420, 301);
    back();

    /* 8 soak 1 min */
    menu_item(7);
    shot("soak_setup");
    tap(60, 82);
    tap(240, 258);
    step_ms(12000);
    shot("soak_running");
    step_ms(50000);
    shot("soak_result");
    expect(results_get(T_SOAK)->st == TS_PASS, "1-min simulated soak PASS (no card)");
    back();

    /* 9 results */
    menu_item(8);
    shot("results");
    tap(79, 301);
    shot("results_details");
    tap(404, 301);          /* back to list */
    tap(243, 301);          /* export without card */
    shot("results_export_blocked");
    tap(404, 301);          /* DONE */
    back();

    /* 6 game with the calibrated (simulated) AD KEY */
    menu_item(5);
    step_ms(100);
    shot("game_title");
    game_t *gm = page_game_state();
    const gk_map_t *km = page_game_keymap();
    expect(km->key[GF_UP] == 2 && km->key[GF_DOWN] == 3 && km->key[GF_FIRE] == 4 &&
               km->key[GF_BOMB] == 1 && km->key[GF_PAUSE] == 5,
           "default keys UP K2 DOWN K3 FIRE K4 BOMB K1 PAUSE K5");
    adk_press(5, 200);
    expect(gm->st == GS_PLAY, "any AD key starts the game");
    int y0 = gm->ship_y;
    adk_press(2, 400);
    expect(gm->ship_y < y0, "K2 (UP) moves the ship up");
    y0 = gm->ship_y;
    adk_press(3, 400);
    expect(gm->ship_y > y0, "K3 (DOWN) moves the ship down");
    gm->invulnerable = true; /* steering test only: rockets/drones ignored */
    for (int t = 0; t < 1000 && gm->stage < 2; t++) {
        g_adk_key = game_bot_key(gm);
        step_ms(40);
        if (t == 150) shot("game_play");
        if (t == 420) shot("game_play_later");
    }
    g_adk_key = 0;
    expect(gm->stage >= 2, "stage 1 cleared steering with AD keys");
    expect(gm->kills > 0, "autofire/bombs destroyed targets");
    step_ms(400);
    adk_press(5, 150);
    expect(gm->st == GS_PAUSED, "K5 (PAUSE) pauses");
    shot("game_paused");
    adk_press(5, 150);
    expect(gm->st == GS_PLAY, "K5 (PAUSE) resumes");
    gm->invulnerable = false;
    int lives = gm->lives;
    g_adk_key = 3; /* DOWN */
    for (int t = 0; t < 200 && gm->st == GS_PLAY; t++) step_ms(20);
    g_adk_key = 0;
    expect(gm->st == GS_DYING, "flying into the floor crashes");
    step_ms(200);
    shot("game_crash");
    step_ms(2500);
    expect(gm->lives == lives - 1, "crash costs one ship");
    expect(gm->hi == 0 || gm->hi >= gm->score, "hi-score bookkeeping");
    back();
    expect(ui_current() == &page_menu, "BACK leaves the game");
    expect(page_game_state()->hi >= 1000, "abandoned game kept as hi-score");

    /* 6 game: KEY SETUP (title button 3; setup buttons on the bottom row) */
    menu_item(5);
    step_ms(100);
    tap(385, 295);
    expect(page_game_in_setup(), "KEY SETUP opens the setup screen");
    step_ms(100);
    shot("game_keys_setup");
    uint32_t fw0 = g_flash_writes;
    tap(61, 298);          /* ASSIGN ALL */
    adk_press(1, 150);     /* UP */
    adk_press(1, 150);     /* same key again: must be rejected */
    adk_press(2, 150);     /* DOWN */
    adk_press(3, 150);     /* FIRE */
    shot("game_keys_assigning");
    adk_press(4, 150);     /* BOMB */
    adk_press(5, 150);     /* PAUSE */
    tap(417, 298);         /* SAVE */
    expect(km->key[GF_UP] == 1 && km->key[GF_DOWN] == 2 && km->key[GF_FIRE] == 3 &&
               km->key[GF_BOMB] == 4 && km->key[GF_PAUSE] == 5,
           "ASSIGN ALL maps keys in press order, repeated key ignored");
    expect(g_flash_writes == fw0 + 1, "SAVE writes the key map to flash once");
    expect(!page_game_in_setup() && gm->st == GS_TITLE, "SAVE returns to the title without starting");
    gk_map_t stored;
    expect(persist_load(PERSIST_SLOT_GAME, GK_MAGIC, GK_VERSION, &stored, sizeof(stored), NULL) ==
                   PERSIST_OK && memcmp(stored.key, km->key, GF_COUNT) == 0,
           "flash record holds the saved map");
    adk_press(4, 150);
    expect(gm->st == GS_PLAY, "any key starts the game after setup");
    y0 = gm->ship_y;
    adk_press(1, 400);
    expect(gm->ship_y < y0, "reassigned UP key (K1) moves the ship up");
    adk_press(5, 150);
    expect(gm->st == GS_PAUSED, "PAUSE on K5 still pauses");
    back();

    /* CHANGE one function, CANCEL discards; CHANGE + SAVE swaps */
    menu_item(5);
    step_ms(100);
    tap(385, 295);
    tap(401, 93 + 36 * GF_PAUSE);  /* CHANGE on the PAUSE row */
    adk_press(3, 150);             /* K3 belongs to FIRE */
    shot("game_keys_change");
    tap(297, 298);                 /* CANCEL */
    expect(km->key[GF_PAUSE] == 5 && km->key[GF_FIRE] == 3 && g_flash_writes == fw0 + 1,
           "CANCEL discards edits and writes nothing");
    tap(385, 295);
    tap(401, 93 + 36 * GF_PAUSE);
    adk_press(3, 150);
    tap(417, 298);                 /* SAVE */
    expect(km->key[GF_PAUSE] == 3 && km->key[GF_FIRE] == 5 && gk_valid(km),
           "CHANGE swaps with the function that had the key");
    tap(385, 295);
    tap(179, 298);                 /* DEFAULTS */
    tap(417, 298);                 /* SAVE */
    expect(gk_is_default(km) && km->key[GF_BOMB] == 1, "DEFAULTS restores UP K2 DOWN K3 FIRE K4 BOMB K1 PAUSE K5");
    expect(g_flash_writes == fw0 + 3, "each SAVE is one flash write");
    back();
    shot("menu_after");

    /* screensaver: only on the menu, dims the backlight, wake touch swallowed */
    expect(!saver_active(), "no screensaver right after activity");
    step_ms(CFG_SAVER_IDLE_S * 1000u - 2000u);
    expect(!saver_active(), "no screensaver before the idle timeout");
    step_ms(3000);
    expect(saver_active(), "screensaver starts after idle timeout on the menu");
    expect(backlight_get_pct() == CFG_SAVER_BL_PCT, "screensaver dims the backlight");
    step_ms(4000);
    shot("screensaver");
    step_ms(9000);
    shot("screensaver_later");
    menu_item(6); /* tap where the AD KEY tile is */
    expect(!saver_active(), "touch wakes the screensaver");
    expect(ui_current() == &page_menu, "waking touch is swallowed (no tile opened)");
    expect(backlight_get_pct() == 100, "backlight restored on wake");
    shot("menu_after_wake");
    menu_item(6);
    expect(ui_current() == &page_adkey, "next touch works normally");
    step_ms(CFG_SAVER_IDLE_S * 1000u + 5000u);
    expect(!saver_active(), "no screensaver inside a test page");
    back();
    step_ms(CFG_SAVER_IDLE_S * 1000u + 1000u);
    expect(saver_active(), "screensaver again on the menu");
    g_adk_key = 2; /* AD KEY press on the (calibrated) simulated module */
    step_ms(300);
    g_adk_key = 0;
    step_ms(300);
    expect(!saver_active(), "AD KEY event wakes the screensaver");
    expect(saver_activations() == 2, "two screensaver activations counted");

    /* boot-recovery style entry into calibration while finger is down */
    press_at(200, 200);
    page_touch_start_calibration();
    step_ms(500);
    g_touch_down = false;
    step_ms(200);
    shot("recovery_cal_after_release");
    /* SIMULATED export fixtures (same generator as the SD export) */
    for (int k = 0; k < RPT_COUNT; k++) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", g_out, report_filename((rpt_kind_t)k));
        FILE *f = fopen(path, "wb");
        rpt_cursor_t c;
        static char chunk[1024];
        report_begin(&c, (rpt_kind_t)k);
        size_t n, total = 0;
        while ((n = report_next(&c, chunk, sizeof(chunk))) > 0) {
            fwrite(chunk, 1, n, f);
            total += n;
        }
        fclose(f);
        printf("export %s: %zu bytes\n", report_filename((rpt_kind_t)k), total);
    }
    printf("screenshots: %d\n", g_shot);
    return sim_audit_report() ? 1 : 0;
}
