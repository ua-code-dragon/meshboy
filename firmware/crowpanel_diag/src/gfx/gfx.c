#include "gfx.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "core/utf8.h"
#include "font_unifont.h"

static uint8_t s_row[LCD_W * 3];

static const font_glyph_t *glyph(uint32_t cp)
{
    int lo = 0, hi = (int)font_unifont_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t c = font_unifont_glyphs[mid].cp;
        if (c == cp) return &font_unifont_glyphs[mid];
        if (c < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}

static const font_glyph_t *glyph_or_replacement(uint32_t cp)
{
    const font_glyph_t *g = glyph(cp);
    return g ? g : glyph(0xFFFD);
}

bool font_has(uint32_t cp)
{
    return glyph(cp) != NULL;
}

int gfx_missing_glyphs(const char *s)
{
    size_t len = strlen(s), i = 0;
    int missing = 0;
    while (i < len) {
        uint32_t cp;
        int n = utf8_decode(s + i, len - i, &cp);
        if (n < 0) {
            missing++;
            i++;
            continue;
        }
        if (!glyph(cp)) missing++;
        i += (size_t)n;
    }
    return missing;
}

int gfx_text_width(const char *s, int scale)
{
    size_t len = strlen(s), i = 0;
    int w = 0;
    while (i < len) {
        uint32_t cp = 0xFFFD;
        int n = utf8_decode(s + i, len - i, &cp);
        i += (n < 0) ? 1u : (size_t)n;
        const font_glyph_t *g = glyph_or_replacement(n < 0 ? 0xFFFD : cp);
        w += (g ? g->w : 8) * scale;
    }
    return w;
}

int gfx_text(int x, int y, const char *s, uint16_t fg, uint16_t bg, int scale, int pad_w)
{
    if (scale < 1) scale = 1;
    int tw = gfx_text_width(s, scale);
    int w = (pad_w > 0) ? pad_w : tw;
#ifdef GFX_AUDIT
    gfx_audit_text(s, x, y, scale, tw, (pad_w > 0 && x + pad_w <= LCD_W) ? pad_w : LCD_W - x);
#endif
    if (x < 0 || y < 0 || x >= LCD_W || y + FONT_H * scale > LCD_H) {
        return 0;
    }
    if (x + w > LCD_W) w = LCD_W - x;
    if (w <= 0) return 0;
    uint8_t fgc[3], bgc[3];
    lcd_565_to_rgb(fg, fgc);
    lcd_565_to_rgb(bg, bgc);
    size_t len = strlen(s);
    lcd_begin_window(x, y, w, FONT_H * scale);
    for (int row = 0; row < FONT_H; row++) {
        int px = 0;
        size_t i = 0;
        while (i < len && px < w) {
            uint32_t cp = 0xFFFD;
            int n = utf8_decode(s + i, len - i, &cp);
            i += (n < 0) ? 1u : (size_t)n;
            const font_glyph_t *g = glyph_or_replacement(n < 0 ? 0xFFFD : cp);
            if (!g) continue;
            int bpr = g->w / 8;
            const uint8_t *bm = &font_unifont_bitmap[g->off + row * bpr];
            for (int b = 0; b < g->w; b++) {
                bool on = (bm[b >> 3] >> (7 - (b & 7))) & 1u;
                const uint8_t *c = on ? fgc : bgc;
                for (int k = 0; k < scale && px < w; k++, px++) {
                    memcpy(&s_row[px * 3], c, 3);
                }
            }
        }
        for (; px < w; px++) {
            memcpy(&s_row[px * 3], bgc, 3);
        }
        for (int k = 0; k < scale; k++) {
            lcd_push_bytes(s_row, (size_t)w * 3u);
        }
    }
    lcd_end();
    return w;
}

int gfx_textf(int x, int y, uint16_t fg, uint16_t bg, int scale, int pad_w, const char *fmt, ...)
{
    char buf[192]; /* one line of Cyrillic: 2 bytes a letter */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    return gfx_text(x, y, buf, fg, bg, scale, pad_w);
}

void gfx_text_center(const rect_t *r, const char *s, uint16_t fg, uint16_t bg, int scale)
{
    int w = gfx_text_width(s, scale);
    if (w > r->w - 4 && scale > 1) {
        scale = 1;
        w = gfx_text_width(s, 1);
    }
    int x = r->x + (r->w - w) / 2;
    int y = r->y + (r->h - FONT_H * scale) / 2;
    if (x < r->x + 1) x = r->x + 1;
    gfx_text(x, y, s, fg, bg, scale, (w > r->w - 2) ? r->w - 2 : 0);
}

void gfx_hline(int x, int y, int w, uint16_t c)
{
    lcd_fill_rect(x, y, w, 1, c);
}

void gfx_vline(int x, int y, int h, uint16_t c)
{
    lcd_fill_rect(x, y, 1, h, c);
}

void gfx_rect(int x, int y, int w, int h, uint16_t c)
{
    gfx_hline(x, y, w, c);
    gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y, h, c);
    gfx_vline(x + w - 1, y, h, c);
}

void gfx_line(int x0, int y0, int x1, int y1, uint16_t c)
{
    if (y0 == y1) {
        if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
        gfx_hline(x0, y0, x1 - x0 + 1, c);
        return;
    }
    if (x0 == x1) {
        if (y1 < y0) { int t = y0; y0 = y1; y1 = t; }
        gfx_vline(x0, y0, y1 - y0 + 1, c);
        return;
    }
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        lcd_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_cross(int x, int y, int r, uint16_t c)
{
    gfx_hline(x - r, y, 2 * r + 1, c);
    gfx_vline(x, y - r, 2 * r + 1, c);
}

void gfx_button(const rect_t *r, const char *label, uint16_t fg, uint16_t bg, uint16_t border,
                int scale)
{
    lcd_fill_rect(r->x + 1, r->y + 1, r->w - 2, r->h - 2, bg);
    gfx_rect(r->x, r->y, r->w, r->h, border);
    gfx_text_center(r, label, fg, bg, scale);
}

void gfx_image(const img_t *img, int x, int y, uint8_t scan_dim_pct)
{
    static uint8_t lv[LCD_W];
    if (!img || !img->rle || img->w > LCD_W) {
        return;
    }
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + img->w > LCD_W ? LCD_W : x + img->w;
    int y1 = y + img->h > LCD_H ? LCD_H : y + img->h;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    /* palette: [0] normal rows, [1] scanline rows; FG = C_FG (0x33,0xFF,0x66) */
    static const uint8_t fg[3] = {0x33, 0xFF, 0x66};
    uint8_t pal[2][16][3];
    unsigned keep = scan_dim_pct > 100 ? 0u : 100u - scan_dim_pct;
    for (unsigned l = 0; l < 16; l++) {
        for (int c = 0; c < 3; c++) {
            unsigned v = (fg[c] * l + 7u) / 15u;
            pal[0][l][c] = (uint8_t)v;
            pal[1][l][c] = (uint8_t)(v * keep / 100u);
        }
    }
    img_rle_t d;
    img_rle_init(&d, img);
    lcd_begin_window(x0, y0, x1 - x0, y1 - y0);
    for (int row = 0; row < img->h; row++) {
        int sy = y + row;
        if (sy >= y1) {
            break;
        }
        img_rle_read(&d, lv, img->w);
        if (sy < y0) {
            continue;
        }
        const uint8_t(*p)[3] = pal[(scan_dim_pct && (sy & 1)) ? 1 : 0];
        uint8_t *o = s_row;
        for (int sx = x0; sx < x1; sx++) {
            const uint8_t *c = p[lv[sx - x] & 0x0F];
            *o++ = c[0];
            *o++ = c[1];
            *o++ = c[2];
        }
        lcd_push_bytes(s_row, (size_t)(x1 - x0) * 3u);
    }
    lcd_end();
}
