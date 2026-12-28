#ifndef LCD_ILI9488_H
#define LCD_ILI9488_H
/*
 * ILI9488 over 4-line SPI (IM=111). In SPI mode the ILI9488 only accepts
 * 18-bit pixels (COLMOD 0x66), i.e. 3 bytes per pixel (R, G, B; upper 6 bits
 * used). There is NO framebuffer: everything is drawn straight into the
 * controller's GRAM through windowed writes (partial updates).
 * The LCD SDO pin is not connected on this board, so GRAM/ID cannot be read.
 */
#include <stdint.h>
#include <stddef.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

void lcd_init(void);
/* Windowed raw write: call lcd_begin_window(), then lcd_push_bytes() with
 * exactly w*h*3 bytes in total, then lcd_end(). */
void lcd_begin_window(int x, int y, int w, int h);
void lcd_push_bytes(const uint8_t *rgb, size_t len);
void lcd_end(void);

void lcd_fill_rect(int x, int y, int w, int h, uint16_t c565);
void lcd_fill_rect_rgb(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b);
void lcd_fill_screen(uint16_t c565);
void lcd_pixel(int x, int y, uint16_t c565);
void lcd_display_on(int on);
void lcd_invert(int on);
uint32_t lcd_spi_hz(void);
static inline void lcd_565_to_rgb(uint16_t c, uint8_t *p)
{
    p[0] = (uint8_t)((c >> 8) & 0xF8);
    p[1] = (uint8_t)((c >> 3) & 0xFC);
    p[2] = (uint8_t)((c << 3) & 0xF8);
}
#endif
