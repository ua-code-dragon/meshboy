#ifndef FONT_UNIFONT_H
#define FONT_UNIFONT_H
#include <stdint.h>
/* 16-px-high bitmap glyphs (width 8 or 16), MSB = leftmost pixel. Generated
 * by tools/gen_font.py from GNU Unifont (OFL-1.1 / GPLv2+ with font
 * embedding exception). Sorted by code point. */
typedef struct {
    uint16_t cp;
    uint8_t w;
    uint16_t off;
} font_glyph_t;
extern const uint16_t font_unifont_count;
extern const font_glyph_t font_unifont_glyphs[];
extern const uint8_t font_unifont_bitmap[];
#endif
