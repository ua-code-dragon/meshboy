/*
 * SIGNAL RUN in game mode. Transferred from crowpanel_diag/src/ui/page_game.c:
 * the drawing is the same, the header, the way back and the sound setting belong
 * to the main firmware. The game logic is shared (crowpanel_diag/src/core).
 *
 * SIGNAL RUN page: renders core/game.c without a framebuffer.
 *  - terrain: each 4-px column remembers what is on screen; per frame only
 *    the rows whose rock/edge/background changed are filled;
 *  - sprites: every live object (and its previous position) is redrawn by
 *    composing terrain + all overlapping sprites into one window, so moving
 *    objects never leave holes in the cave walls;
 *  - fixed 40 ms frames, one step per frame, no catch-up bursts.
 * Typical frame: a few ms of SPI; a full redraw (stage start) ~60 ms.
 */
#include "ui/page_game.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "gfx/gfx.h"
#include "core/gamekeys.h"
#include "gfx/images.h"
#include "hal/outputs.h"
#include "hal/persist.h"
#include "lang/mb_lang.h"
#include "ui/page_adkey.h"
#include "pico/stdlib.h"
#include "mb.h"

#define PF_Y0 (HEADER_H + 2)
_Static_assert(PF_Y0 + GM_H == LCD_H, "playfield fills the screen below the header");
_Static_assert(GM_W == LCD_W, "playfield is full width");

#define DRW_SHIP GO_NTYPES
#define SLOT_SHIP GM_MAX_OBJ
#define C_ROCK RGB565(0x0A, 0x38, 0x16)

static game_t s_g;
static bool s_init, s_map_ok;
static uint64_t s_next;
static uint32_t s_presses[ADK_NSTATES];
static gk_map_t s_map;                 /* function -> AD key in use */
static persist_status_t s_map_ps = PERSIST_EMPTY;
static char s_note[160];               /* one-shot line on the title; UTF-8 */
static uint16_t s_note_color;
static void setup_open(void);
static void setup_close(void);
static void setup_tick(uint64_t now);
static bool setup_touch(const touch_ev_t *ev);
static bool s_setup;
static uint16_t s_dc[GM_COLS], s_df[GM_COLS]; /* terrain as currently drawn */
static uint8_t s_line[GM_W * 3];

typedef struct {
    int16_t x, y, w, h; /* playfield coords; w == 0: nothing */
    uint8_t type, state;
    int16_t aux;
} drw_t;
static drw_t s_cur[GM_MAX_OBJ + 1], s_prev[GM_MAX_OBJ + 1];

/* ------------------------------------------------------------ palette */
static const uint8_t P_BG[3] = {0x00, 0x00, 0x00}, P_ROCK[3] = {0x0A, 0x38, 0x16},
                     P_FG[3] = {0x33, 0xFF, 0x66}, P_DIM[3] = {0x18, 0x70, 0x30},
                     P_AMBER[3] = {0xFF, 0xB0, 0x00}, P_RED[3] = {0xFF, 0x30, 0x30},
                     P_CYAN[3] = {0x40, 0xE0, 0xFF}, P_WHITE[3] = {0xFF, 0xFF, 0xFF},
                     P_YELLOW[3] = {0xFF, 0xE0, 0x00};

static const uint8_t *pal(char ch)
{
    switch (ch) {
    case '#': return P_FG;
    case '+': return P_DIM;
    case 'o': return P_AMBER;
    case 'r': return P_RED;
    case 'c': return P_CYAN;
    case 'w': return P_WHITE;
    case 'y': return P_YELLOW;
    default: return NULL; /* '.' = transparent */
    }
}

/* ------------------------------------------- sprites (1x, drawn at 2x) */
static const char *const k_ship[6] = { /* courier drone, 24x12 on screen */
    "....#.......",
    "....#.......",
    "..#######...",
    "o#++cc+####.",
    "o##########w",
    "..#......#..",
};
static const char *const k_rocket[11] = { /* 12x24 (row 11 = exhaust) */
    "..ww..",
    ".rwwr.",
    ".rrrr.",
    ".r##r.",
    ".rrrr.",
    ".rrrr.",
    ".r##r.",
    ".rrrr.",
    "rrrrrr",
    "r.rr.r",
    "r....r",
};
static const char *const k_jammer[10] = { /* jamming tower, 16x20 */
    "o......o",
    ".o....o.",
    "..oooo..",
    "...##...",
    "..#..#..",
    "..#..#..",
    ".#.##.#.",
    ".#....#.",
    "#.#..#.#",
    "########",
};
static const char *const k_drone[8] = { /* 16x16 */
    "r..rr..r",
    ".r.rr.r.",
    "..rrrr..",
    "rrrwwrrr",
    "rrrwwrrr",
    "..rrrr..",
    ".r.rr.r.",
    "r..rr..r",
};
static const char *const k_relay[24] = { /* relay mast, 20x48 */
    "....yy....",
    "....##....",
    "....##....",
    "...#..#...",
    "...####...",
    "...#..#...",
    "..#.##.#..",
    "..#....#..",
    "..######..",
    "..#.##.#..",
    ".#......#.",
    ".########.",
    ".#.#..#.#.",
    ".#..##..#.",
    ".#.#..#.#.",
    "#.#....#.#",
    "##########",
    "#.#.##.#.#",
    "#..#..#..#",
    "#.#.##.#.#",
    "##......##",
    "#.######.#",
    "##########",
    "cccccccccc",
};

static const uint8_t *drw_px(const drw_t *d, int lx, int ly)
{
    int r = ly >> 1, c = lx >> 1;
    switch (d->type) {
    case DRW_SHIP: return pal(k_ship[r][c]);
    case GO_SHOT: return ly == 0 ? P_WHITE : P_CYAN;
    case GO_BOMB: return (lx + ly) & 1 ? P_AMBER : P_YELLOW;
    case GO_JAMMER: return pal(k_jammer[r][c]);
    case GO_DRONE: return pal(k_drone[r][c]);
    case GO_ROCKET:
        if (r == 11) {
            return (d->state && (c == 2 || c == 3)) ? ((s_g.frame & 1) ? P_AMBER : P_YELLOW) : NULL;
        }
        return pal(k_rocket[r][c]);
    case GO_RELAY:
        if (r == 0 && (s_g.frame & 8)) return NULL; /* beacon blinks */
        return pal(k_relay[r][c]);
    case GO_BOOM: {
        int dx = lx - 12, dy = ly - 12, d2 = dx * dx + dy * dy, rad = 3 + d->aux;
        if (d2 <= rad * rad && d2 >= (rad - 3) * (rad - 3)) return (d->aux & 2) ? P_RED : P_YELLOW;
        if (d->aux < 4 && d2 <= 9) return P_WHITE;
        return NULL;
    }
    default: return NULL;
    }
}

/* ------------------------------------------------------------ terrain */
static const uint8_t *terrain_px(int x, int y)
{
    int col = x / GM_CW, c = s_dc[col], f = s_df[col];
    if (y < c - 2 || y >= f + 2) return P_ROCK;
    if (y < c || y >= f) return P_FG;
    return P_BG;
}

static void fill_seg(int col, int a, int b, int lo, int hi, uint16_t color)
{
    if (a < lo) a = lo;
    if (b > hi) b = hi;
    if (a < b) lcd_fill_rect(col * GM_CW, PF_Y0 + a, GM_CW, b - a, color);
}

/* redraw rows [y0, y1) of one column from s_dc/s_df */
static void draw_col_span(int col, int y0, int y1, bool skip_bg)
{
    int c = s_dc[col], f = s_df[col];
    fill_seg(col, 0, c - 2, y0, y1, C_ROCK);
    fill_seg(col, c - 2, c, y0, y1, C_FG);
    if (!skip_bg) fill_seg(col, c, f, y0, y1, C_BG);
    fill_seg(col, f, f + 2, y0, y1, C_FG);
    fill_seg(col, f + 2, GM_H, y0, y1, C_ROCK);
}

static void terrain_deltas(void)
{
    for (int i = 0; i < GM_COLS; i++) {
        int nc = game_ceil(&s_g, i), nf = game_floor(&s_g, i);
        if (nc != s_dc[i]) {
            int lo = (nc < s_dc[i] ? nc : s_dc[i]) - 2, hi = nc > s_dc[i] ? nc : s_dc[i];
            s_dc[i] = (uint16_t)nc;
            draw_col_span(i, lo < 0 ? 0 : lo, hi, false);
        }
        if (nf != s_df[i]) {
            int lo = nf < s_df[i] ? nf : s_df[i], hi = (nf > s_df[i] ? nf : s_df[i]) + 2;
            s_df[i] = (uint16_t)nf;
            draw_col_span(i, lo, hi > GM_H ? GM_H : hi, false);
        }
    }
}

/* ------------------------------------------------------------ sprites */
static bool touches(const drw_t *a, const drw_t *b)
{
    return a->x <= b->x + b->w && b->x <= a->x + a->w && a->y <= b->y + b->h && b->y <= a->y + a->h;
}

static void compose(int x, int y, int w, int h)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > GM_W) w = GM_W - x;
    if (y + h > GM_H) h = GM_H - y;
    if (w <= 0 || h <= 0) return;
    const drw_t *list[GM_MAX_OBJ + 1];
    int n = 0;
    for (int i = 0; i <= GM_MAX_OBJ; i++) {
        const drw_t *d = &s_cur[i];
        if (d->w && d->x < x + w && x < d->x + d->w && d->y < y + h && y < d->y + d->h) {
            list[n++] = d;
        }
    }
    lcd_begin_window(x, PF_Y0 + y, w, h);
    for (int yy = y; yy < y + h; yy++) {
        uint8_t *o = s_line;
        for (int xx = x; xx < x + w; xx++) {
            const uint8_t *p = terrain_px(xx, yy);
            for (int k = 0; k < n; k++) {
                const drw_t *d = list[k];
                if (xx >= d->x && xx < d->x + d->w && yy >= d->y && yy < d->y + d->h) {
                    const uint8_t *q = drw_px(d, xx - d->x, yy - d->y);
                    if (q) p = q;
                }
            }
            *o++ = p[0];
            *o++ = p[1];
            *o++ = p[2];
        }
        lcd_push_bytes(s_line, (size_t)w * 3u);
    }
    lcd_end();
}

static void collect(void)
{
    memset(s_cur, 0, sizeof(s_cur));
    for (int i = 0; i < GM_MAX_OBJ; i++) {
        const gm_obj_t *o = &s_g.obj[i];
        if (o->type == GO_NONE) continue;
        s_cur[i] = (drw_t){o->x, o->y, o->w, o->h, o->type, o->state, o->aux};
    }
    if (s_g.st != GS_DYING && s_g.st != GS_OVER) {
        s_cur[SLOT_SHIP] = (drw_t){GM_SHIP_X, s_g.ship_y, GM_SHIP_W, GM_SHIP_H, DRW_SHIP, 0, 0};
    }
}

static void draw_objects(void)
{
    collect();
    for (int i = 0; i <= GM_MAX_OBJ; i++) {
        const drw_t *a = &s_prev[i], *b = &s_cur[i];
        if (a->w && b->w && touches(a, b)) {
            int x0 = a->x < b->x ? a->x : b->x, y0 = a->y < b->y ? a->y : b->y;
            int x1 = a->x + a->w > b->x + b->w ? a->x + a->w : b->x + b->w;
            int y1 = a->y + a->h > b->y + b->h ? a->y + a->h : b->y + b->h;
            compose(x0, y0, x1 - x0, y1 - y0);
        } else {
            if (a->w) compose(a->x, a->y, a->w, a->h);
            if (b->w) compose(b->x, b->y, b->w, b->h);
        }
    }
    memcpy(s_prev, s_cur, sizeof(s_prev));
}

static void full_redraw(void)
{
    lcd_fill_rect(0, PF_Y0, GM_W, GM_H, C_BG);
    for (int i = 0; i < GM_COLS; i++) {
        s_dc[i] = (uint16_t)game_ceil(&s_g, i);
        s_df[i] = (uint16_t)game_floor(&s_g, i);
        draw_col_span(i, 0, GM_H, true);
    }
    memset(s_prev, 0, sizeof(s_prev));
    draw_objects();
}

/* ---------------------------------------------------------- HUD & text */
/* Right-aligned at x = LCD_W - 12, so its width may differ by language (up
 * to 28 columns); the header title stays left of x = 240. */
static int s_hud_x = LCD_W; /* left end of the HUD as drawn */
static void draw_hud(void)
{
    if (toast_active()) return;
    char t[64];
    snprintf(t, sizeof(t), TXT_GAME_HUD, (unsigned long)s_g.score, (unsigned long)s_g.hi, s_g.stage,
             s_g.lives);
    int x = LCD_W - 12 - gfx_text_width(t, 1);
    if (x > s_hud_x) lcd_fill_rect(s_hud_x, 7, x - s_hud_x, FONT_H, C_PANEL); /* got shorter */
    s_hud_x = x;
    gfx_text(x, 7, t, C_FG, C_PANEL, 1, LCD_W - 4 - x);
}

/* Screen names of the game functions; the USB console keeps gk_func_name() */
static const char *func_text(int f)
{
    static const char *const k[GF_COUNT] = {TXT_GAME_F_UP, TXT_GAME_F_DOWN, TXT_GAME_F_FIRE,
                                            TXT_GAME_F_BOMB, TXT_GAME_F_PAUSE};
    return (unsigned)f < GF_COUNT ? k[f] : "?";
}

static void overlay(const char *l1, const char *l2, uint16_t color)
{
    rect_t r = {90, PF_Y0 + 104, 300, 76};
    lcd_fill_rect(r.x, r.y, r.w, r.h, C_BG);
    gfx_rect(r.x, r.y, r.w, r.h, color);
    gfx_rect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, color);
    rect_t a = {r.x, r.y + 10, r.w, 32}, b = {r.x, r.y + 46, r.w, 20};
    gfx_text_center(&a, l1, color, C_BG, 2);
    gfx_text_center(&b, l2, C_FG, C_BG, 1);
}

static const char *key_label(uint8_t k)
{
    return adk_state_label(adk_rt_cal(), k);
}

/* title screen buttons */
static ui_btn_t s_btns[3] = {
    {{8, PF_Y0 + 244, 150, 38}, TXT_GAME_AUTOFIRE_ON, 0},
    {{166, PF_Y0 + 244, 124, 38}, TXT_GAME_SOUND_ON, 1},
    {{298, PF_Y0 + 244, 174, 38}, TXT_GAME_KEY_SETUP, 2},
};

static int n_btns(void)
{
    s_btns[2].label = adk_rt_ready() ? TXT_GAME_KEY_SETUP : TXT_GAME_OPEN_ADKEY;
    return 3;
}

static void update_labels(void)
{
    s_btns[0].label = s_g.autofire ? TXT_GAME_AUTOFIRE_ON : TXT_GAME_AUTOFIRE_OFF;
    s_btns[1].label = g_set.sound ? TXT_GAME_SOUND_ON : TXT_GAME_SOUND_OFF;
}

static void draw_prompt(bool on)
{
    if (adk_rt_ready()) {
        gfx_text(16, PF_Y0 + 214, TXT_GAME_PRESS_START, on ? C_ACCENT : C_DIM, C_BG, 1, 300);
    } else {
        gfx_text(16, PF_Y0 + 176, TXT_GAME_UNCAL1, C_ORANGE, C_BG, 1, 300);
        gfx_text(16, PF_Y0 + 194, TXT_GAME_UNCAL2, C_ORANGE, C_BG, 1, 300);
    }
}

static void draw_title(void)
{
    lcd_fill_rect(0, PF_Y0, GM_W, GM_H, C_BG);
    gfx_image(&img_mascot_saver, LCD_W - (int)img_mascot_saver.w - 12, PF_Y0 + 22, 0);
    gfx_text(16, PF_Y0 + 6, TXT_GAME_NAME, C_FG, C_BG, 3, 0);
    gfx_text(16, PF_Y0 + 62, TXT_GAME_ABOUT1, C_DIM, C_BG, 1, 0);
    gfx_text(16, PF_Y0 + 80, TXT_GAME_ABOUT2, C_DIM, C_BG, 1, 0);
    gfx_text(16, PF_Y0 + 98, TXT_GAME_ABOUT3, C_DIM, C_BG, 1, 0);
    gfx_text(16, PF_Y0 + 116, TXT_GAME_ABOUT4, C_DIM, C_BG, 1, 0);
    if (adk_rt_ready()) {
        gfx_textf(16, PF_Y0 + 140, C_FG, C_BG, 1, 316, "%s: %s   %s: %s", func_text(GF_UP),
                  key_label(s_map.key[GF_UP]), func_text(GF_DOWN), key_label(s_map.key[GF_DOWN]));
        gfx_textf(16, PF_Y0 + 158, C_FG, C_BG, 1, 316, "%s: %s   %s: %s", func_text(GF_FIRE),
                  key_label(s_map.key[GF_FIRE]), func_text(GF_BOMB), key_label(s_map.key[GF_BOMB]));
        gfx_textf(16, PF_Y0 + 176, C_FG, C_BG, 1, 316, "%s: %s", func_text(GF_PAUSE),
                  key_label(s_map.key[GF_PAUSE]));
    }
    if (s_note[0]) {
        /* below the mascot when the keys are ready (the only time a note is
         * set): the whole width */
        gfx_text(16, PF_Y0 + (adk_rt_ready() ? 194 : 140), s_note, s_note_color, C_BG, 1,
                 adk_rt_ready() ? LCD_W - 32 : 316);
        s_note[0] = '\0'; /* shown once */
    } else {
        gfx_textf(16, PF_Y0 + (adk_rt_ready() ? 194 : 140), C_DIM, C_BG, 1, 316, TXT_GAME_HISCORE,
                  (unsigned long)s_g.hi);
    }
    draw_prompt(true);
    update_labels();
    ui_btn_reset();
    ui_draw_btns(s_btns, n_btns());
}

/* --------------------------------------------------------------- input */
static void sync_presses(void)
{
    for (uint8_t k = 1; k <= ADK_NKEYS; k++) s_presses[k] = adk_rt_key_presses(k);
}

static gm_input_t read_input(void)
{
    gm_input_t in = {0};
    bool pressed[ADK_NSTATES] = {0};
    for (uint8_t k = 1; k <= ADK_NKEYS; k++) {
        uint32_t p = adk_rt_key_presses(k);
        if (p != s_presses[k]) {
            pressed[k] = true;
            in.start = true;
            s_presses[k] = p;
        }
    }
    uint8_t held = adk_rt_held();
    in.up = held == s_map.key[GF_UP];
    in.down = held == s_map.key[GF_DOWN];
    in.fire = held == s_map.key[GF_FIRE];
    in.bomb = held == s_map.key[GF_BOMB];
    in.bomb_press = pressed[s_map.key[GF_BOMB]];
    in.pause = pressed[s_map.key[GF_PAUSE]];
    return in;
}

static void sound(uint32_t ev)
{
    if (!g_set.sound) return;
    if (ev & GE_CRASH) buzzer_beep(220, 400);
    else if (ev & GE_CLEAR) buzzer_beep(2700, 250);
    else if (ev & GE_BOOM) buzzer_beep(1400, 35);
    else if (ev & GE_BOMB) buzzer_beep(600, 25);
}

/* ---------------------------------------------------------------- page */
static void render(void)
{
    uint32_t ev = s_g.events;
    if (s_g.st == GS_TITLE) {
        if (ev & GE_STATE) {
            draw_title();
            draw_hud();
        } else if ((s_g.frame % 12) == 0 && adk_rt_ready()) {
            draw_prompt((s_g.frame / 12) & 1);
        }
        return;
    }
    if (ev & GE_RESET) {
        full_redraw();
    } else if (s_g.st == GS_PLAY || s_g.st == GS_DYING) {
        terrain_deltas();
        draw_objects();
    }
    if (ev & (GE_HUD | GE_STATE | GE_RESET)) {
        draw_hud();
    }
    if (ev & GE_STATE) {
        char l1[48], l2[96]; /* UTF-8 */
        switch (s_g.st) {
        case GS_PAUSED:
            snprintf(l2, sizeof(l2), TXT_GAME_PAUSED_HINT, key_label(s_map.key[GF_PAUSE]));
            overlay(TXT_GAME_PAUSED, l2, C_ACCENT);
            break;
        case GS_CLEAR:
            snprintf(l1, sizeof(l1), TXT_GAME_STAGE_CLEAR, s_g.stage);
            snprintf(l2, sizeof(l2), TXT_GAME_RELAY, 1000 * s_g.stage);
            overlay(l1, l2, C_FG);
            break;
        case GS_OVER:
            snprintf(l2, sizeof(l2), TXT_GAME_OVER_HINT, (unsigned long)s_g.score);
            overlay(TXT_GAME_OVER, l2, C_RED);
            break;
        default:
            break;
        }
    }
}

/* Key map saved by this page or by the diagnostic firmware */
static void load_map(void)
{
    gk_map_t m;
    if (s_map_ok) return;
    s_map_ok = true;
    s_map_ps = persist_load(PERSIST_SLOT_GAME, GK_MAGIC, GK_VERSION, &m, sizeof(m), NULL);
    if (s_map_ps == PERSIST_OK && gk_valid(&m)) {
        s_map = m;
    } else {
        if (s_map_ps == PERSIST_OK) s_map_ps = PERSIST_CORRUPT;
        gk_default(&s_map);
    }
}

void page_game_header(void)
{
    ui_header(TXT_GAME_NAME, true);
    draw_hud();
}

static void enter(void)
{
    load_map();
    if (!s_init) {
        game_init(&s_g, (uint32_t)time_us_64() | 1u);
        s_init = true;
    }
    s_setup = false;
    sync_presses();
    lcd_fill_screen(C_BG);
    page_game_header();
    draw_title();
    s_next = time_us_64();
}

static void leave(void)
{
    s_setup = false; /* unsaved key edits are discarded */
    /* leaving mid-game abandons it; its score still counts for HI */
    if (s_g.score > s_g.hi) s_g.hi = s_g.score;
    s_g.st = GS_TITLE;
}

static void tick(uint64_t now)
{
    if (s_setup) {
        setup_tick(now);
        return;
    }
    if (now < s_next) return;
    s_next += GM_FRAME_MS * 1000ull;
    if (s_next <= now) s_next = now + GM_FRAME_MS * 1000ull; /* no catch-up burst */
    if (s_g.st == GS_TITLE) s_g.seed = (uint32_t)now | 1u;   /* new caverns every game */
    gm_input_t in = read_input();
    game_step(&s_g, &in);
    sound(s_g.events);
    render();
}

static void touch(const touch_ev_t *ev)
{
    if (s_setup) {
        setup_touch(ev);
        return;
    }
    if (ui_back_pressed(ev)) {
        ui_goto(&page_games);
        return;
    }
    if (s_g.st != GS_TITLE) return;
    int id = ui_btn_event(s_btns, n_btns(), ev);
    if (id == 0) {
        s_g.autofire = !s_g.autofire;
    } else if (id == 1) {
        g_set.sound = !g_set.sound;
    } else if (id == 2) {
        if (adk_rt_ready()) {
            setup_open();
        } else {
            ui_goto(&page_adkey);
        }
        return;
    }
    if (id == 0 || id == 1) {
        update_labels();
        ui_draw_btn(&s_btns[id], false);
    }
}

/* ----------------------------------------------------------- key setup */
#define SU_ROW_Y(i) (PF_Y0 + 44 + (i) * 36)
#define SU_MSG_Y (PF_Y0 + 228)
enum { SB_ALL = 10, SB_DEFAULTS, SB_CANCEL, SB_SAVE, SB_CHANGE0 };
static ui_btn_t s_su_btns[4 + GF_COUNT] = {
    {{4, PF_Y0 + 248, 114, 36}, TXT_GAME_SU_ALL, SB_ALL},
    {{122, PF_Y0 + 248, 114, 36}, TXT_GAME_SU_DEFAULTS, SB_DEFAULTS},
    {{240, PF_Y0 + 248, 114, 36}, TXT_GAME_CANCEL, SB_CANCEL},
    {{358, PF_Y0 + 248, 118, 36}, TXT_GAME_SAVE, SB_SAVE},
};
static gk_map_t s_edit;
static gk_seq_t s_seq;
static int s_wait = -1;        /* function waiting for a key (single change) */
static char s_msg[192];        /* UTF-8 */
static uint16_t s_msg_color;
static uint64_t s_blink;
static bool s_blink_on;

static int awaited(void)
{
    if (s_seq.active) return s_seq.step;
    return s_wait;
}

static void su_msg(uint16_t color, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void su_msg(uint16_t color, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_msg, sizeof(s_msg), fmt, ap);
    va_end(ap);
    s_msg_color = color;
    gfx_text(8, SU_MSG_Y, s_msg, s_msg_color, C_BG, 1, LCD_W - 16);
}

static void su_draw_row(int f)
{
    int y = SU_ROW_Y(f);
    bool wait = awaited() == f;
    bool pending = s_seq.active && f > s_seq.step;
    uint16_t c = wait ? C_ACCENT : (pending ? C_DIM : C_FG);
    lcd_fill_rect(0, y, 320, 34, C_BG);
    gfx_text(16, y + 9, func_text(f), c, C_BG, 1, 72);
    if (wait) {
        gfx_text(96, y + 9, s_blink_on ? TXT_GAME_SU_WAIT : "", C_ACCENT, C_BG, 1, 220);
    } else {
        uint8_t k = s_edit.key[f];
        gfx_text(96, y + 1, key_label(k), c, C_BG, 2, 0);
        int x = 96 + gfx_text_width(key_label(k), 2) + 10;
        /* ends before the CHANGE button at x = 330 */
        gfx_textf(x, y + 9, C_DIM, C_BG, 1, x < 326 ? 326 - x : 0,
                  pending ? TXT_GAME_SU_KEYNO_OLD : TXT_GAME_SU_KEYNO, k);
    }
    ui_draw_btn(&s_su_btns[4 + f], wait);
}

static void su_draw_rows(void)
{
    for (int f = 0; f < GF_COUNT; f++) su_draw_row(f);
}

static void su_prompt(void)
{
    int f = awaited();
    if (f >= 0) {
        su_msg(C_ACCENT, TXT_GAME_SU_PROMPT, func_text(f),
               s_seq.active ? (f == 0 ? "  (1/5)" : f == 1 ? "  (2/5)" : f == 2 ? "  (3/5)"
                                : f == 3 ? "  (4/5)" : "  (5/5)") : "");
    }
}

static void setup_open(void)
{
    s_setup = true;
    s_edit = s_map;
    s_seq.active = false;
    s_wait = -1;
    s_blink_on = true;
    sync_presses();
    for (int f = 0; f < GF_COUNT; f++) {
        s_su_btns[4 + f] = (ui_btn_t){{330, (int16_t)(SU_ROW_Y(f) + 1), 142, 32}, TXT_GAME_SU_CHANGE,
                                      SB_CHANGE0 + f};
    }
    lcd_fill_rect(0, PF_Y0, GM_W, GM_H, C_BG);
    gfx_text(16, PF_Y0 + 6, TXT_GAME_SU_TITLE, C_FG, C_BG, 2, 0);
    gfx_text(180, PF_Y0 + 14, TXT_GAME_SU_SUBTITLE, C_DIM, C_BG, 1, 0);
    ui_btn_reset();
    su_draw_rows();
    ui_draw_btns(s_su_btns, 4);
    su_msg(C_DIM, "%s", TXT_GAME_SU_HELP);
}

static void setup_close(void)
{
    s_setup = false;
    sync_presses(); /* a setup key press must not start the game */
    s_g.st = GS_TITLE;
    draw_title();
    draw_hud();
    s_next = time_us_64();
}

static void su_key(uint8_t k)
{
    if (s_seq.active) {
        gk_seq_result_t r = gk_seq_key(&s_seq, k);
        if (r == GKS_TAKEN) {
            int f = -1;
            for (int i = 0; i < s_seq.step; i++)
                if (s_seq.map.key[i] == k) f = i;
            su_msg(C_ORANGE, TXT_GAME_SU_TAKEN, key_label(k), func_text(f < 0 ? 0 : f));
            return;
        }
        s_edit = s_seq.map;
        su_draw_rows();
        if (r == GKS_DONE) {
            su_msg(C_FG, "%s", TXT_GAME_SU_DONE);
        } else {
            su_prompt();
        }
        return;
    }
    if (s_wait >= 0) {
        int other = gk_func_of(&s_edit, k);
        gk_func_t f = (gk_func_t)s_wait;
        uint8_t old = s_edit.key[f];
        gk_assign(&s_edit, f, k);
        s_wait = -1;
        su_draw_rows();
        if (other >= 0 && other != (int)f) {
            su_msg(C_FG, TXT_GAME_SU_MOVED, func_text(f), key_label(k), func_text(other), key_label(old));
        } else {
            su_msg(C_FG, "%s = %s", func_text(f), key_label(k));
        }
        return;
    }
    int f = gk_func_of(&s_edit, k);
    su_msg(C_DIM, TXT_GAME_SU_KEYINFO, key_label(k), k, f >= 0 ? func_text(f) : "-");
}

static void setup_tick(uint64_t now)
{
    for (uint8_t k = 1; k <= ADK_NKEYS; k++) {
        uint32_t p = adk_rt_key_presses(k);
        if (p != s_presses[k]) {
            s_presses[k] = p;
            su_key(k);
        }
    }
    if (now >= s_blink) {
        s_blink = now + 400000u;
        s_blink_on = !s_blink_on;
        int f = awaited();
        if (f >= 0) su_draw_row(f);
    }
}

static bool setup_touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        setup_close(); /* header BACK = CANCEL */
        return true;
    }
    int id = ui_btn_event(s_su_btns, 4 + GF_COUNT, ev);
    if (id < 0) return false;
    switch (id) {
    case SB_ALL:
        gk_seq_start(&s_seq, &s_edit);
        s_wait = -1;
        su_draw_rows();
        su_prompt();
        break;
    case SB_DEFAULTS:
        gk_default(&s_edit);
        s_seq.active = false;
        s_wait = -1;
        su_draw_rows();
        su_msg(C_FG, "%s %s %s %s %s %s %s %s %s %s %s", TXT_GAME_SU_DEFAULTS_MSG,
               func_text(GF_UP), key_label(s_edit.key[GF_UP]), func_text(GF_DOWN),
               key_label(s_edit.key[GF_DOWN]), func_text(GF_FIRE), key_label(s_edit.key[GF_FIRE]),
               func_text(GF_BOMB), key_label(s_edit.key[GF_BOMB]), func_text(GF_PAUSE),
               key_label(s_edit.key[GF_PAUSE]));
        break;
    case SB_CANCEL:
        setup_close();
        break;
    case SB_SAVE:
        if (s_seq.active) {
            su_msg(C_ORANGE, "%s", TXT_GAME_SU_FINISH);
            break;
        }
        s_map = s_edit;
        s_map_ps = persist_save(PERSIST_SLOT_GAME, GK_MAGIC, GK_VERSION, &s_map, sizeof(s_map));
        if (s_map_ps == PERSIST_OK) {
            snprintf(s_note, sizeof(s_note), "%s", TXT_GAME_KEYS_SAVED);
            s_note_color = C_GREEN;
        } else {
            snprintf(s_note, sizeof(s_note), TXT_GAME_KEYS_NOT_SAVED, persist_status_text(s_map_ps));
            s_note_color = C_RED;
        }
        setup_close();
        break;
    default:
        if (id >= SB_CHANGE0 && id < SB_CHANGE0 + GF_COUNT) {
            s_seq.active = false;
            s_wait = id - SB_CHANGE0;
            s_blink_on = true;
            su_draw_rows();
            su_prompt();
        }
        break;
    }
    return true;
}

const gk_map_t *page_game_keymap(void)
{
    load_map();
    return &s_map;
}

bool page_game_in_setup(void)
{
    return s_setup;
}

uint32_t page_game_hiscore(void)
{
    return s_g.hi;
}

game_t *page_game_state(void)
{
    return &s_g;
}

const page_t page_game = {"game", enter, leave, tick, touch};
