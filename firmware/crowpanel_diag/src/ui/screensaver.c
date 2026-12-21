#include "screensaver.h"
#include "board.h"
#include "config.h"
#include "core/results.h"
#include "gfx/gfx.h"
#include "gfx/images.h"
#include "hal/outputs.h"
#include "lang/lang.h"
#include "page_adkey.h"
#include "touch_input.h"

#define CAPTION_Y (LCD_H - FONT_H - 2)
#define AREA_H (CAPTION_Y - 2) /* the mascot never overlaps the caption */

static bool s_active, s_swallow;
static uint64_t s_last_activity, s_next_frame;
static const page_t *s_page;
static uint32_t s_adk_events, s_activations, s_caption_s;
static uint8_t s_saved_bl;
static int s_x, s_y, s_vx, s_vy;

static uint32_t adk_event_sum(void)
{
    const adk_counts_t *c = adk_rt_counts();
    return c->presses + c->releases + c->unknown_faults;
}

static bool any_test_running(void)
{
    for (int i = 0; i < T_COUNT; i++) {
        if (results_get((test_id_t)i)->st == TS_RUNNING) {
            return true;
        }
    }
    return false;
}

static bool allowed(void)
{
    return CFG_SAVER_IDLE_S > 0 && ui_current() == &page_menu && !any_test_running() &&
           !tin_pressed() && !buzzer_active();
}

static void caption(uint64_t now_us)
{
    uint32_t s = (uint32_t)(now_us / 1000000u);
    if (s == s_caption_s) {
        return;
    }
    s_caption_s = s;
    int p, f, b, n;
    results_counts(&p, &f, &b, &n);
    gfx_textf(4, CAPTION_Y, f ? C_RED : C_DIM, C_BG, 1, LCD_W - 8,
              FW_NAME TXT_SAVER_CAPTION,
              (unsigned long)(s / 3600u), (unsigned long)((s / 60u) % 60u),
              (unsigned long)(s % 60u), p, f);
}

static void start(uint64_t now_us)
{
    const img_t *im = &img_mascot_saver;
    s_active = true;
    s_swallow = false;
    s_activations++;
    s_saved_bl = backlight_get_pct();
    lcd_fill_screen(C_BG);
    backlight_set_pct(CFG_SAVER_BL_PCT);
    s_x = (LCD_W - im->w) / 2;
    s_y = (AREA_H - im->h) / 2;
    s_vx = CFG_SAVER_STEP_PX;
    s_vy = CFG_SAVER_STEP_PX;
    gfx_image(im, s_x, s_y, 0);
    s_caption_s = 0xFFFFFFFFu;
    caption(now_us);
    s_next_frame = now_us + CFG_SAVER_FRAME_MS * 1000ull;
}

static void stop(bool redraw)
{
    s_active = false;
    backlight_set_pct(s_saved_bl);
    if (redraw) {
        ui_redraw();
    }
}

static void frame(uint64_t now_us)
{
    const img_t *im = &img_mascot_saver;
    int nx = s_x + s_vx, ny = s_y + s_vy;
    if (nx < 0 || nx > LCD_W - im->w) {
        s_vx = -s_vx;
        nx = s_x + s_vx;
    }
    if (ny < 0 || ny > AREA_H - im->h) {
        s_vy = -s_vy;
        ny = s_y + s_vy;
    }
    gfx_image(im, nx, ny, 0);
    /* clear only the strips the move uncovered (no framebuffer) */
    if (nx > s_x) lcd_fill_rect(s_x, s_y, nx - s_x, im->h, C_BG);
    if (nx < s_x) lcd_fill_rect(nx + im->w, s_y, s_x - nx, im->h, C_BG);
    if (ny > s_y) lcd_fill_rect(s_x, s_y, im->w, ny - s_y, C_BG);
    if (ny < s_y) lcd_fill_rect(s_x, ny + im->h, im->w, s_y - ny, C_BG);
    s_x = nx;
    s_y = ny;
    caption(now_us);
    s_next_frame += CFG_SAVER_FRAME_MS * 1000ull;
    if (s_next_frame <= now_us) {
        s_next_frame = now_us + CFG_SAVER_FRAME_MS * 1000ull; /* no catch-up burst */
    }
}

void saver_init(uint64_t now_us)
{
    s_last_activity = now_us;
    s_page = ui_current();
    s_adk_events = adk_event_sum();
}

void saver_activity(uint64_t now_us)
{
    s_last_activity = now_us;
    if (s_active) {
        stop(true);
    }
}

bool saver_filter_touch(const touch_ev_t *ev, uint64_t now_us)
{
    if (s_active) {
        saver_activity(now_us);
        s_swallow = ev->type != TE_UP; /* eat the rest of the waking touch */
        return true;
    }
    s_last_activity = now_us;
    if (s_swallow) {
        if (ev->type == TE_UP) {
            s_swallow = false;
        }
        return true;
    }
    return false;
}

bool saver_service(uint64_t now_us)
{
    const page_t *p = ui_current();
    if (p != s_page) {
        s_page = p;
        s_last_activity = now_us;
        if (s_active) {
            stop(false); /* e.g. serial "touch-cal": the new page drew itself */
            return false;
        }
    }
    uint32_t ev = adk_event_sum();
    if (ev != s_adk_events) {
        s_adk_events = ev;
        saver_activity(now_us);
    }
    if (s_active) {
        if (now_us >= s_next_frame) {
            frame(now_us);
        }
        return true;
    }
    if (allowed() && now_us - s_last_activity >= CFG_SAVER_IDLE_S * 1000000ull) {
        start(now_us);
    }
    return s_active;
}

bool saver_active(void)
{
    return s_active;
}

uint32_t saver_activations(void)
{
    return s_activations;
}
