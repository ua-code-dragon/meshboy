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
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "gfx/gfx.h"
#include "gfx/images.h"
#include "hal/outputs.h"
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
static bool s_init;
static uint64_t s_next;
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

static const char *key_label(key_func_t f)
{
    return keys_label(keys_map()->in[f]);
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
        gfx_textf(16, PF_Y0 + 140, C_FG, C_BG, 1, 316, "%s: %s   %s: %s", TXT_GAME_F_UP, key_label(KF_UP),
                  TXT_GAME_F_DOWN, key_label(KF_DOWN));
        gfx_textf(16, PF_Y0 + 158, C_FG, C_BG, 1, 316, "%s: %s, %s   %s: %s, %s", TXT_GAME_F_FIRE,
                  key_label(KF_RIGHT), key_label(KF_FIRE), TXT_GAME_F_BOMB, key_label(KF_LEFT), key_label(KF_BOMB));
        gfx_textf(16, PF_Y0 + 176, C_FG, C_BG, 1, 316, "%s: %s", TXT_GAME_F_PAUSE, key_label(KF_ENTER));
    }
    gfx_textf(16, PF_Y0 + (adk_rt_ready() ? 194 : 140), C_DIM, C_BG, 1, 316, TXT_GAME_HISCORE,
              (unsigned long)s_g.hi);
    draw_prompt(true);
    update_labels();
    ui_btn_reset();
    ui_draw_btns(s_btns, n_btns());
}

/* --------------------------------------------------------------- input */
static keywatch_t s_keys;

/* Without the AD KEY only the buttons steer, if the key setup says so */
static bool can_steer(void)
{
    return adk_rt_ready() || (keys_map()->in[KF_UP] > KI_AD_LAST && keys_map()->in[KF_DOWN] > KI_AD_LAST);
}

/* The ship moves up and down only, so RIGHT also fires and LEFT also drops a
 * bomb: the game can be played with the five AD keys alone. The AD KEY reports
 * one key at a time; with FIRE and BOMB on buttons both work while steering. */
static gm_input_t read_input(void)
{
    gm_input_t in = {0};
    bool pressed[KF_COUNT];
    for (int f = 0; f < KF_COUNT; f++) {
        pressed[f] = keys_pressed(&s_keys, (key_func_t)f);
        in.start |= pressed[f] && can_steer();
    }
    in.up = keys_held(KF_UP);
    in.down = keys_held(KF_DOWN);
    in.fire = keys_held(KF_FIRE) || keys_held(KF_RIGHT);
    in.bomb = keys_held(KF_BOMB) || keys_held(KF_LEFT);
    in.bomb_press = pressed[KF_BOMB] || pressed[KF_LEFT];
    in.pause = pressed[KF_ENTER];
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
            snprintf(l2, sizeof(l2), TXT_GAME_PAUSED_HINT, key_label(KF_ENTER));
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

void page_game_header(void)
{
    ui_header(TXT_GAME_NAME, true);
    draw_hud();
}

static void enter(void)
{
    if (!s_init) {
        game_init(&s_g, (uint32_t)time_us_64() | 1u);
        s_init = true;
    }
    keys_sync(&s_keys);
    lcd_fill_screen(C_BG);
    page_game_header();
    draw_title();
    s_next = time_us_64();
}

static void leave(void)
{
    /* leaving mid-game abandons it; its score still counts for HI */
    if (s_g.score > s_g.hi) s_g.hi = s_g.score;
    s_g.st = GS_TITLE;
}

static void tick(uint64_t now)
{
    if (s_g.st == GS_TITLE && keys_pressed(&s_keys, KF_BOMB)) {
        ui_goto(&page_games);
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
        if (adk_rt_ready()) keys_open();
        else ui_goto(&page_adkey);
        return;
    }
    if (id == 0 || id == 1) {
        update_labels();
        ui_draw_btn(&s_btns[id], false);
    }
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
