/*
 * Brick breaker: draws core/bricks.c without a framebuffer, in the way of
 * SIGNAL RUN (page_signal_run.c). Bricks are filled once and wiped when they
 * break; whatever moves is composed with the bricks and everything near it into
 * one small window, so nothing flickers and nothing is left behind.
 * It can be played with the keys or by touch alone.
 */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "gfx/images.h"
#include "lang/mb_lang.h"
#include "mb.h"
#include "pico/stdlib.h"
#include "ui/page_adkey.h"

#define PF_Y0 (HEADER_H + 2)
_Static_assert(PF_Y0 + BR_H == LCD_H && BR_W == LCD_W, "the playfield fills the screen below the header");
#define MSG_Y (PF_Y0 + 164)   /* messages: between the bricks and the platform */
#define MSG_H 76
_Static_assert(MSG_Y >= PF_Y0 + BR_BOTTOM && MSG_Y + MSG_H <= PF_Y0 + BR_PAD_Y - BR_BALL, "messages cover no brick");
#define WIDE_ENDS 100         /* frames: the platform blinks before it shrinks */

static br_t s_g;
static bool s_init;
static uint64_t s_next;
enum { FR_PLAY, FR_MESSAGE, FR_STAGE, FR_KINDS };
static uint32_t s_frame_us[FR_KINDS]; /* the longest frame so far: moving, with a message, a new stage */
static uint16_t s_row[BR_ROWS]; /* bricks on the screen */
#define LINE_W 160            /* a moving wide platform fits; RAM is short */
static uint8_t s_line[LINE_W * 3];
static keywatch_t s_keys;

/* ------------------------------------------------------------ pictures */
enum { D_BALL = 1, D_MULTI, D_WIDE, D_PAD };
#define SLOT_FALL BR_BALLS
#define SLOT_PAD (SLOT_FALL + BR_BONUSES)
#define SLOTS (SLOT_PAD + 1)
typedef struct {
    int16_t x, y, w, h;       /* playfield; w == 0: nothing */
    uint8_t type, look;
} drw_t;
static drw_t s_cur[SLOTS], s_prev[SLOTS];

/* FG and DIM exactly as lcd_fill_rect() makes them from C_FG and C_DIM */
static const uint8_t P_BG[3] = {0x00, 0x00, 0x00}, P_FG[3] = {0x30, 0xFC, 0x60}, P_DIM[3] = {0x18, 0x70, 0x30},
                     P_AMBER[3] = {0xFF, 0xB0, 0x00}, P_CYAN[3] = {0x40, 0xE0, 0xFF}, P_WHITE[3] = {0xFF, 0xFF, 0xFF};

/* drawn at 2x; '.' is transparent, a blank is black */
static const char *const k_ball[BR_BALL / 2] = {".ww.", "wwww", "wwww", ".ww."};
static const char *const k_multi[BR_BONUS_H / 2] = { /* three balls */
    ".cccccccccc.",
    "c          c",
    "c ww ww ww c",
    "c ww ww ww c",
    "c          c",
    ".cccccccccc.",
};
static const char *const k_wide[BR_BONUS_H / 2] = { /* an arrow to both sides */
    ".oooooooooo.",
    "o  w    w  o",
    "o wwwwwwww o",
    "o wwwwwwww o",
    "o  w    w  o",
    ".oooooooooo.",
};

static const uint8_t *pal(char ch)
{
    switch (ch) {
    case 'c': return P_CYAN;
    case 'o': return P_AMBER;
    case 'w': return P_WHITE;
    case ' ': return P_BG;
    default: return NULL;
    }
}

static const uint8_t *drw_px(const drw_t *d, int lx, int ly)
{
    switch (d->type) {
    case D_BALL: return pal(k_ball[ly >> 1][lx >> 1]);
    case D_MULTI: return pal(k_multi[ly >> 1][lx >> 1]);
    case D_WIDE: return pal(k_wide[ly >> 1][lx >> 1]);
    case D_PAD:
        if ((lx < 2 || lx >= d->w - 2) && (ly < 2 || ly >= d->h - 2)) return NULL; /* round corners */
        return lx < 6 || lx >= d->w - 6 || d->look ? P_AMBER : P_FG;
    default: return NULL;
    }
}

/* the same picture as draw_brick() */
static const uint8_t *field_px(int x, int y)
{
    int r = (y - BR_TOP) / BR_CH, c = x / BR_CW;
    if (y < BR_TOP || r >= BR_ROWS || !(s_row[r] >> c & 1)) return P_BG;
    int lx = x - c * BR_CW, ly = y - BR_TOP - r * BR_CH;
    if (!lx || !ly || lx == BR_CW - 1 || ly == BR_CH - 1) return P_BG;
    return lx == 1 || ly == 1 || lx == BR_CW - 2 || ly == BR_CH - 2 ? P_FG : P_DIM;
}

static void draw_brick(int r, int c)
{
    int x = c * BR_CW, y = PF_Y0 + BR_TOP + r * BR_CH;
    lcd_fill_rect(x + 1, y + 1, BR_CW - 2, BR_CH - 2, C_FG);
    lcd_fill_rect(x + 2, y + 2, BR_CW - 4, BR_CH - 4, C_DIM);
}

/* ------------------------------------------------------------- drawing */
static void compose(int x, int y, int w, int h)
{
    if (y + h > BR_H) h = BR_H - y;
    if (w <= 0 || h <= 0) return;
    for (; w > LINE_W; x += LINE_W, w -= LINE_W) compose(x, y, LINE_W, h);
    const drw_t *list[SLOTS];
    int n = 0;
    for (int i = 0; i < SLOTS; i++) {
        const drw_t *d = &s_cur[i];
        if (d->w && d->x < x + w && x < d->x + d->w && d->y < y + h && y < d->y + d->h) list[n++] = d;
    }
    lcd_begin_window(x, PF_Y0 + y, w, h);
    for (int yy = y; yy < y + h; yy++) {
        uint8_t *o = s_line;
        for (int xx = x; xx < x + w; xx++, o += 3) {
            const uint8_t *p = field_px(xx, yy);
            for (int k = 0; k < n; k++) {
                const drw_t *d = list[k];
                if (xx < d->x || xx >= d->x + d->w || yy < d->y || yy >= d->y + d->h) continue;
                const uint8_t *q = drw_px(d, xx - d->x, yy - d->y);
                if (q) p = q;
            }
            memcpy(o, p, 3);
        }
        lcd_push_bytes(s_line, (size_t)w * 3u);
    }
    lcd_end();
}

static void collect(void)
{
    memset(s_cur, 0, sizeof(s_cur));
    bool moving = s_g.st != BRS_CLEAR && s_g.st != BRS_OVER;
    for (int i = 0; i < BR_BALLS && moving; i++)
        if (s_g.ball[i].on)
            s_cur[i] = (drw_t){(int16_t)(s_g.ball[i].x / 256), (int16_t)(s_g.ball[i].y / 256), BR_BALL, BR_BALL, D_BALL, 0};
    for (int i = 0; i < BR_BONUSES && moving; i++) {
        const br_fall_t *f = &s_g.fall[i];
        if (f->type)
            s_cur[SLOT_FALL + i] = (drw_t){f->x, f->y, BR_BONUS_W, BR_BONUS_H, f->type == BRB_MULTI ? D_MULTI : D_WIDE, 0};
    }
    bool amber = s_g.wide > WIDE_ENDS || (s_g.wide & 8);
    s_cur[SLOT_PAD] = (drw_t){s_g.pad_x, BR_PAD_Y, s_g.pad_w, BR_PAD_H, D_PAD, amber};
}

/* all: also what has not changed */
static void draw_objects(bool all)
{
    collect();
    for (int i = 0; i < SLOTS; i++) {
        const drw_t *a = &s_prev[i], *b = &s_cur[i];
        if (!all && !memcmp(a, b, sizeof(*a))) continue;
        if (a->w && b->w && a->x <= b->x + b->w && b->x <= a->x + a->w && a->y <= b->y + b->h && b->y <= a->y + a->h) {
            int x0 = a->x < b->x ? a->x : b->x, y0 = a->y < b->y ? a->y : b->y;
            int x1 = a->x + a->w > b->x + b->w ? a->x + a->w : b->x + b->w;
            int y1 = a->y + a->h > b->y + b->h ? a->y + a->h : b->y + b->h;
            compose(x0, y0, x1 - x0, y1 - y0);
        } else {
            compose(a->x, a->y, a->w, a->h);
            compose(b->x, b->y, b->w, b->h);
        }
    }
    memcpy(s_prev, s_cur, sizeof(s_prev));
}

static void wipe_bricks(void)
{
    for (int r = 0; r < BR_ROWS; r++) {
        unsigned gone = s_row[r] & ~(unsigned)s_g.row[r];
        s_row[r] = s_g.row[r];
        for (int c = 0; gone; c++, gone >>= 1)
            if (gone & 1u) lcd_fill_rect(c * BR_CW, PF_Y0 + BR_TOP + r * BR_CH, BR_CW, BR_CH, C_BG);
    }
}

static void full_redraw(void)
{
    lcd_fill_rect(0, PF_Y0, BR_W, BR_H, C_BG);
    memcpy(s_row, s_g.row, sizeof(s_row));
    for (int r = 0; r < BR_ROWS; r++)
        for (int c = 0; c < BR_COLS; c++)
            if (s_row[r] >> c & 1) draw_brick(r, c);
    memset(s_prev, 0, sizeof(s_prev));
    draw_objects(true);
}

/* Right-aligned; the title in the header ends before x = 200. */
static int s_hud_x = LCD_W;
static void draw_hud(void)
{
    if (toast_active()) return;
    char t[64];
    snprintf(t, sizeof(t), TXT_GAME_HUD, (unsigned long)s_g.score, (unsigned long)s_g.hi, s_g.stage, s_g.lives);
    int x = LCD_W - 12 - gfx_text_width(t, 1);
    if (x > s_hud_x) lcd_fill_rect(s_hud_x, 7, x - s_hud_x, FONT_H, C_PANEL); /* got shorter */
    s_hud_x = x;
    gfx_text(x, 7, t, C_FG, C_PANEL, 1, LCD_W - 4 - x);
}

static const char *key_label(key_func_t f)
{
    return keys_label(keys_map()->in[f]);
}

static rect_t s_msg;          /* what the message covers: only that is wiped, the whole band takes 14 ms */

static void overlay(const char *l1, const char *l2, uint16_t color)
{
    rect_t r = {90, MSG_Y, 300, MSG_H};
    s_msg = r;
    lcd_fill_rect(r.x, r.y, r.w, r.h, C_BG);
    gfx_rect(r.x, r.y, r.w, r.h, color);
    gfx_rect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, color);
    rect_t a = {r.x, (int16_t)(r.y + 10), r.w, 32}, b = {r.x, (int16_t)(r.y + 46), r.w, 20};
    gfx_text_center(&a, l1, color, C_BG, 2);
    gfx_text_center(&b, l2, C_FG, C_BG, 1);
}

/* what stands between the bricks and the platform in this state */
static void message(void)
{
    char l1[48], l2[96]; /* UTF-8 */
    switch (s_g.st) {
    case BRS_READY: {
        rect_t r = {0, MSG_Y + 28, LCD_W, 20};
        s_msg = r;
        snprintf(l2, sizeof(l2), TXT_BB_READY, key_label(KF_ENTER));
        gfx_text_center(&r, l2, C_ACCENT, C_BG, 1);
        break;
    }
    case BRS_PAUSED:
        snprintf(l2, sizeof(l2), TXT_BB_PAUSED_HINT, key_label(KF_ENTER));
        overlay(TXT_GAME_PAUSED, l2, C_ACCENT);
        break;
    case BRS_CLEAR:
        snprintf(l1, sizeof(l1), TXT_GAME_STAGE_CLEAR, s_g.stage);
        snprintf(l2, sizeof(l2), TXT_BB_CLEARED, 100 * s_g.stage);
        overlay(l1, l2, C_FG);
        break;
    case BRS_OVER:
        snprintf(l2, sizeof(l2), TXT_BB_OVER_HINT, (unsigned long)s_g.score, key_label(KF_ENTER));
        overlay(TXT_GAME_OVER, l2, C_RED);
        break;
    default:
        break;
    }
}

/* --------------------------------------------------------------- title */
enum { B_PLAY = 0, B_SOUND, B_KEYS };
static ui_btn_t s_btns[3] = {
    {{8, PF_Y0 + 244, 150, 38}, TXT_GAMES_PLAY, B_PLAY},
    {{166, PF_Y0 + 244, 124, 38}, TXT_GAME_SOUND_ON, B_SOUND},
    {{298, PF_Y0 + 244, 174, 38}, TXT_GAME_KEY_SETUP, B_KEYS},
};

static void update_labels(void)
{
    s_btns[B_SOUND].label = g_set.sound ? TXT_GAME_SOUND_ON : TXT_GAME_SOUND_OFF;
    s_btns[B_KEYS].label = adk_rt_ready() ? TXT_GAME_KEY_SETUP : TXT_GAME_OPEN_ADKEY;
}

static void draw_title(void)
{
    lcd_fill_rect(0, PF_Y0, BR_W, BR_H, C_BG);
    gfx_image(&img_mascot_saver, LCD_W - (int)img_mascot_saver.w - 12, PF_Y0 + 22, 0);
    gfx_text(16, PF_Y0 + 6, TXT_BB_NAME, C_FG, C_BG, 3, 0);
    gfx_text(16, PF_Y0 + 58, TXT_BB_ABOUT1, C_DIM, C_BG, 1, 0);
    gfx_text(16, PF_Y0 + 76, TXT_BB_ABOUT2, C_DIM, C_BG, 1, 0);
    memset(s_row, 0, sizeof(s_row));
    memset(s_cur, 0, sizeof(s_cur));
    s_cur[0] = (drw_t){24, 98, BR_BONUS_W, BR_BONUS_H, D_MULTI, 0};
    s_cur[1] = (drw_t){24, 118, BR_BONUS_W, BR_BONUS_H, D_WIDE, 0};
    for (int i = 0; i < 2; i++) compose(s_cur[i].x, s_cur[i].y, BR_BONUS_W, BR_BONUS_H);
    gfx_text(60, PF_Y0 + 96, TXT_BB_MULTI, C_FG, C_BG, 1, 0);
    gfx_text(60, PF_Y0 + 116, TXT_BB_WIDE, C_FG, C_BG, 1, 0);
    if (adk_rt_ready()) {
        gfx_textf(16, PF_Y0 + 142, C_FG, C_BG, 1, 316, "%s: %s   %s: %s", TXT_KEYS_F_LEFT, key_label(KF_LEFT),
                  TXT_KEYS_F_RIGHT, key_label(KF_RIGHT));
        gfx_textf(16, PF_Y0 + 160, C_FG, C_BG, 1, 316, "%s: %s, %s   %s: %s", TXT_BB_LAUNCH, key_label(KF_ENTER),
                  key_label(KF_FIRE), TXT_GAME_F_PAUSE, key_label(KF_ENTER));
    } else {
        gfx_text(16, PF_Y0 + 151, TXT_BB_NO_KEYS, C_ORANGE, C_BG, 1, 316);
    }
    gfx_text(16, PF_Y0 + 182, TXT_BB_TOUCH1, C_FG, C_BG, 1, 0);
    gfx_text(16, PF_Y0 + 200, TXT_BB_TOUCH2, C_FG, C_BG, 1, 0);
    gfx_textf(16, PF_Y0 + 222, C_DIM, C_BG, 1, 316, TXT_GAME_HISCORE, (unsigned long)s_g.hi);
    update_labels();
    ui_btn_reset();
    ui_draw_btns(s_btns, 3);
}

/* --------------------------------------------------------------- input */
/* Touch: the platform follows the finger. Letting go launches the ball or goes
 * on, but only if the finger came down while the game was waiting: a finger
 * that has just lost a ball does not launch the next one. */
static int s_finger = -1;
static bool s_steer, s_waiting, s_go, s_pause;

static void input_reset(void)
{
    s_finger = -1;
    s_steer = s_waiting = s_go = s_pause = false;
    keys_sync(&s_keys);
}

static void quit(void)
{
    s_g.st = BRS_TITLE;
    ui_goto(&page_games);
}

static void touch(const touch_ev_t *ev)
{
    if (ui_back_pressed(ev)) {
        quit();
        return;
    }
    if (s_g.st == BRS_TITLE) {
        int id = ui_btn_event(s_btns, 3, ev);
        if (id == B_PLAY) s_go = true;
        else if (id == B_SOUND) {
            g_set.sound = !g_set.sound;
            update_labels();
            ui_draw_btn(&s_btns[B_SOUND], false);
        } else if (id == B_KEYS) {
            if (adk_rt_ready()) keys_open();
            else ui_goto(&page_adkey);
        }
        return;
    }
    if (ev->type == TE_DOWN) {
        s_steer = ev->y >= HEADER_H;
        s_waiting = s_steer && s_g.st != BRS_PLAY;
        if (!s_steer && ev->x > 100) s_pause = true; /* on the score */
    }
    if (ev->type == TE_UP) {
        s_go |= s_waiting;
        s_steer = s_waiting = false;
    }
    s_finger = !s_steer ? -1 : ev->x < 0 ? 0 : ev->x;
}

static br_input_t read_input(void)
{
    bool enter = keys_pressed(&s_keys, KF_ENTER), fire = keys_pressed(&s_keys, KF_FIRE);
    br_input_t in = {
        .dir = (int8_t)(keys_held(KF_RIGHT) - keys_held(KF_LEFT)),
        .target = (int16_t)s_finger,
        .go = enter || fire || s_go,
        .pause = enter || s_pause, /* counts only while a ball is moving, go only while none is */
    };
    s_go = s_pause = false;
    return in;
}

/* ---------------------------------------------------------------- page */
static void sound(uint32_t ev)
{
    if (s_g.st == BRS_OVER && (ev & BRE_STATE)) beep(220, 400);
    else if (ev & BRE_LOST) beep(330, 250);
    else if (s_g.st == BRS_CLEAR && (ev & BRE_STATE)) beep(2700, 250);
    else if (ev & BRE_BONUS) beep(2200, 80);
    else if (ev & BRE_BRICK) beep(1500, 20);
    else if (ev & BRE_PAD) beep(900, 20);
}

static void render(void)
{
    uint32_t ev = s_g.events;
    if (s_g.st == BRS_TITLE) return;
    if (ev & BRE_RESET) {
        full_redraw();
    } else {
        bool go_on = (ev & BRE_STATE) && s_g.st == BRS_PLAY;
        if (go_on) lcd_fill_rect(s_msg.x, s_msg.y, s_msg.w, s_msg.h, C_BG);
        wipe_bricks();
        draw_objects(go_on);
    }
    if (ev & BRE_HUD) draw_hud();
    if (ev & BRE_STATE) message();
}

void page_bricks_header(void)
{
    ui_header(TXT_BB_NAME, true);
    draw_hud();
}

static void enter(void)
{
    if (!s_init) {
        s_init = true;
        br_init(&s_g, 1);
    }
    input_reset();
    lcd_fill_screen(C_BG);
    page_bricks_header();
    if (s_g.st == BRS_TITLE) draw_title();
    else {
        full_redraw();
        message();
    }
    s_next = time_us_64();
}

/* MODE in the middle of a game: it waits, GAMES comes back to it */
static void leave(void)
{
    br_pause(&s_g);
}

static void tick(uint64_t now)
{
    if (keys_pressed(&s_keys, KF_BOMB)) { /* the first press only pauses */
        if (s_g.st == BRS_PLAY) s_pause = true;
        else if (s_g.st != BRS_READY && s_g.st != BRS_CLEAR) {
            quit();
            return;
        }
    }
    if (now < s_next) return;
    s_next += BR_FRAME_MS * 1000ull;
    if (s_next <= now) s_next = now + BR_FRAME_MS * 1000ull; /* no catch-up burst */
    if (s_g.st == BRS_TITLE || s_g.st == BRS_OVER) s_g.seed = (uint32_t)now | 1u; /* new bricks every game */
    br_input_t in = read_input();
    br_step(&s_g, &in);
    sound(s_g.events);
    render();
    uint32_t us = (uint32_t)(time_us_64() - now);
    int k = s_g.events & BRE_RESET ? FR_STAGE : s_g.events & BRE_STATE ? FR_MESSAGE : FR_PLAY;
    if (us > s_frame_us[k]) s_frame_us[k] = us;
}

br_t *bricks_state(void)
{
    return &s_g;
}

bool bricks_running(void)
{
    return s_g.st != BRS_TITLE && s_g.st != BRS_OVER;
}

void bricks_info(void)
{
    static const char *const k[] = {"title", "ready", "playing", "paused", "stage clear", "over"};
    printf("bricks: %s, stage %d, lives %d, score %lu, high score %lu, bricks left %d, balls %d\n", k[s_g.st], s_g.stage,
           s_g.lives, (unsigned long)s_g.score, (unsigned long)s_g.hi, s_g.left, br_balls(&s_g));
    printf("bricks: longest frame %lu us, with a message %lu us, new stage %lu us\n", (unsigned long)s_frame_us[FR_PLAY],
           (unsigned long)s_frame_us[FR_MESSAGE], (unsigned long)s_frame_us[FR_STAGE]);
}

const page_t page_bricks = {"bricks", enter, leave, tick, touch};
