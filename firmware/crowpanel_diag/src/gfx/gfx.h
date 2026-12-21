#ifndef GFX_H
#define GFX_H
#include <stdbool.h>
#include <stdint.h>
#include "core/img_rle.h"
#include "hal/lcd_ili9488.h"

#define FONT_H 16

/* "Meshboy" phosphor theme (RGB565) */
#define C_BG      RGB565(0, 0, 0)
#define C_FG      RGB565(0x33, 0xFF, 0x66)
#define C_DIM     RGB565(0x18, 0x70, 0x30)
#define C_PANEL   RGB565(0x06, 0x22, 0x0E)
#define C_ACCENT  RGB565(0xFF, 0xB0, 0x00)
#define C_WHITE   RGB565(0xFF, 0xFF, 0xFF)
#define C_BLACK   RGB565(0, 0, 0)
#define C_RED     RGB565(0xFF, 0x30, 0x30)
#define C_GREEN   RGB565(0x00, 0xFF, 0x00)
#define C_BLUE    RGB565(0x00, 0x00, 0xFF)
#define C_YELLOW  RGB565(0xFF, 0xE0, 0x00)
#define C_ORANGE  RGB565(0xFF, 0x80, 0x00)
#define C_GRAY    RGB565(0x80, 0x80, 0x80)
#define C_CYAN    RGB565(0x40, 0xE0, 0xFF)
#define C_MAGENTA RGB565(0xFF, 0x00, 0xFF)

typedef struct {
    int16_t x, y, w, h;
} rect_t;

static inline bool rect_hit(const rect_t *r, int x, int y)
{
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

bool font_has(uint32_t cp);
int gfx_missing_glyphs(const char *s);
int gfx_text_width(const char *s, int scale);
/* Draw one line of UTF-8 text with opaque background. If pad_w > 0 the
 * field is exactly pad_w pixels wide (text clipped, remainder filled with
 * bg) so shorter new text fully overwrites older text. Returns width. */
int gfx_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale, int pad_w);
int gfx_textf(int x, int y, uint16_t fg, uint16_t bg, int scale, int pad_w, const char *fmt, ...)
    __attribute__((format(printf, 7, 8)));
void gfx_text_center(const rect_t *r, const char *s, uint16_t fg, uint16_t bg, int scale);
void gfx_rect(int x, int y, int w, int h, uint16_t c);
void gfx_hline(int x, int y, int w, uint16_t c);
void gfx_vline(int x, int y, int h, uint16_t c);
void gfx_line(int x0, int y0, int x1, int y1, uint16_t c);
void gfx_cross(int x, int y, int r, uint16_t c);
void gfx_button(const rect_t *r, const char *label, uint16_t fg, uint16_t bg, uint16_t border,
                int scale);

/* Draw a 16-level RLE image (core/img_rle.h) at x,y, clipped to the screen.
 * Level L is C_FG's colour scaled by L/15 (matches tools/gen_image.py).
 * scan_dim_pct > 0 darkens every odd screen row by that percentage (CRT
 * scanline look). Streams row by row: no image-sized buffer. */
void gfx_image(const img_t *img, int x, int y, uint8_t scan_dim_pct);

#ifdef GFX_AUDIT
/* Host simulation only (tests/sim): told about every text that is drawn, its
 * width and the room it had (pixels), to find text that does not fit. */
void gfx_audit_text(const char *s, int x, int y, int scale, int width, int room);
/* Text drawn between gfx_audit_data(true) and (false) is data, such as C source
 * or a file listing: the audit still checks its room, not its language. */
void gfx_audit_data(bool on);
#else
#define gfx_audit_data(on) ((void)0)
#endif
#endif
