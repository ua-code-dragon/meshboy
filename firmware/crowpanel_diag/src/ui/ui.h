#ifndef UI_H
#define UI_H
#include <stdbool.h>
#include <stdint.h>
#include "core/results.h"
#include "gfx/gfx.h"

#define HEADER_H 30
#define CONTENT_Y (HEADER_H + 2)

typedef enum { TE_DOWN = 1, TE_MOVE, TE_UP } touch_ev_type_t;

typedef struct {
    touch_ev_type_t type;
    int16_t x, y;          /* calibrated display coordinates (may be off-screen) */
    uint16_t rx, ry, rz;   /* raw XPT2046 values */
    uint64_t t_us;
    uint32_t hold_ms;      /* for MOVE/UP: time since DOWN */
} touch_ev_t;

typedef struct page {
    const char *title;
    void (*enter)(void);
    void (*leave)(void);
    void (*tick)(uint64_t now_us);
    void (*touch)(const touch_ev_t *ev);
} page_t;

typedef struct {
    rect_t r;
    const char *label;
    int id;
} ui_btn_t;

void ui_goto(const page_t *p);
const page_t *ui_current(void);
void ui_dispatch_touch(const touch_ev_t *ev);
void ui_tick(uint64_t now_us);
void ui_redraw(void);

/* Standard header with optional Back button (top-left 80x30). */
void ui_header(const char *title, bool back);
void ui_header_clock(uint64_t now_us); /* refreshes uptime in the header */
bool ui_back_pressed(const touch_ev_t *ev); /* true on UP inside Back */
void ui_clear_content(void);
uint16_t ui_status_color(test_status_t st);
void ui_footer(const char *msg, uint16_t color); /* one line at the bottom */

void ui_draw_btn(const ui_btn_t *b, bool pressed);
void ui_draw_btns(const ui_btn_t *b, int n);
/* Generic press/release handling: highlights on DOWN, returns the button id
 * on UP when released inside the same button, else -1. */
int ui_btn_event(const ui_btn_t *b, int n, const touch_ev_t *ev);
void ui_btn_reset(void);

/* Pages */
extern const page_t page_menu, page_status, page_display, page_touch, page_keyboard,
    page_sd, page_buttons, page_adkey, page_soak, page_results, page_game;
#endif
