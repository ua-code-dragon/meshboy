#include "lcd_ili9488.h"
#include <string.h>
#include "board.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include "spi_bus.h"

/* Line buffer for fills: 4 full landscape lines, 3 bytes per pixel. */
#define FILL_PIX (LCD_W * 4)
static uint8_t s_fill[FILL_PIX * 3];

static void dc(int data)
{
    gpio_put(PIN_LCD_DC, data ? 1 : 0);
}

static void cmd(uint8_t c)
{
    dc(0);
    bus_write(&c, 1);
    dc(1);
}

static void data(const uint8_t *d, size_t n)
{
    dc(1);
    bus_write(d, n);
}

static void cmd_data(uint8_t c, const uint8_t *d, size_t n)
{
    cmd(c);
    if (n) {
        data(d, n);
    }
}

#define CMDN(c, ...)                                         \
    do {                                                     \
        static const uint8_t _d[] = {__VA_ARGS__};           \
        cmd_data((c), _d, sizeof(_d));                       \
    } while (0)

void lcd_init(void)
{
    gpio_init(PIN_LCD_DC);
    gpio_set_dir(PIN_LCD_DC, GPIO_OUT);
    gpio_put(PIN_LCD_DC, 1);
    gpio_init(PIN_LCD_RST);
    gpio_set_dir(PIN_LCD_RST, GPIO_OUT);

    /* Hardware reset, timing as vendor TFT_eSPI 2.5.43 TFT_eSPI::init() */
    gpio_put(PIN_LCD_RST, 1);
    sleep_ms(5);
    gpio_put(PIN_LCD_RST, 0);
    sleep_ms(20);
    gpio_put(PIN_LCD_RST, 1);
    sleep_ms(150);

    bus_acquire(BUS_LCD);
    cmd(0x01); /* SWRESET (TFT_eSPI also issues it after HW reset) */
    bus_release(BUS_LCD);
    sleep_ms(150);

    bus_acquire(BUS_LCD);
    /* Verbatim register sequence of vendor TFT_Drivers/ILI9488_Init.h */
    CMDN(0xE0, 0x00, 0x03, 0x09, 0x08, 0x16, 0x0A, 0x3F, 0x78, 0x4C, 0x09, 0x0A, 0x08, 0x16,
         0x1A, 0x0F);                                  /* positive gamma */
    CMDN(0xE1, 0x00, 0x16, 0x19, 0x03, 0x0F, 0x05, 0x32, 0x45, 0x46, 0x04, 0x0E, 0x0D, 0x35,
         0x37, 0x0F);                                  /* negative gamma */
    CMDN(0xC0, 0x17, 0x15);                            /* power control 1 */
    CMDN(0xC1, 0x41);                                  /* power control 2 */
    CMDN(0xC5, 0x00, 0x12, 0x80);                      /* VCOM */
    CMDN(0x36, 0x48);                                  /* MADCTL: MX, BGR */
    CMDN(0x3A, 0x66);                                  /* 18-bit colour for SPI */
    CMDN(0xB0, 0x00);                                  /* interface mode */
    CMDN(0xB1, 0xA0);                                  /* frame rate */
    CMDN(0xB4, 0x02);                                  /* inversion control */
    CMDN(0xB6, 0x02, 0x02, 0x3B);                      /* display function */
    CMDN(0xB7, 0xC6);                                  /* entry mode */
    CMDN(0xF7, 0xA9, 0x51, 0x2C, 0x82);                /* adjust control 3 */
    cmd(0x11);                                         /* sleep out */
    bus_release(BUS_LCD);
    sleep_ms(120);
    bus_acquire(BUS_LCD);
    cmd(0x29);                                         /* display on */
    /* vendor: tft.setRotation(1) -> MADCTL = MV | BGR (landscape 480x320) */
    CMDN(0x36, 0x28);
    /* vendor: tft.invertDisplay(false) -> INVOFF */
    cmd(0x20);
    bus_release(BUS_LCD);
    sleep_ms(25);
}

void lcd_display_on(int on)
{
    bus_acquire(BUS_LCD);
    cmd(on ? 0x29 : 0x28);
    bus_release(BUS_LCD);
}

void lcd_invert(int on)
{
    bus_acquire(BUS_LCD);
    cmd(on ? 0x21 : 0x20);
    bus_release(BUS_LCD);
}

static void set_window(int x0, int y0, int x1, int y1)
{
    uint8_t ca[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
    uint8_t pa[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
    cmd_data(0x2A, ca, 4);
    cmd_data(0x2B, pa, 4);
    cmd(0x2C);
}

/* Clip to the screen; returns 0 if nothing is visible. */
static int clip(int *x, int *y, int *w, int *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > LCD_W) *w = LCD_W - *x;
    if (*y + *h > LCD_H) *h = LCD_H - *y;
    return (*w > 0 && *h > 0);
}

void lcd_begin_window(int x, int y, int w, int h)
{
    bus_acquire(BUS_LCD);
    set_window(x, y, x + w - 1, y + h - 1);
    dc(1);
}

void lcd_push_bytes(const uint8_t *rgb, size_t len)
{
    bus_write(rgb, len);
}

void lcd_end(void)
{
    bus_release(BUS_LCD);
}

void lcd_fill_rect_rgb(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    if (!clip(&x, &y, &w, &h)) {
        return;
    }
    uint32_t total = (uint32_t)w * (uint32_t)h;
    uint32_t n = total < FILL_PIX ? total : FILL_PIX;
    for (uint32_t i = 0; i < n; i++) {
        s_fill[3 * i] = r;
        s_fill[3 * i + 1] = g;
        s_fill[3 * i + 2] = b;
    }
    lcd_begin_window(x, y, w, h);
    while (total) {
        uint32_t k = total < n ? total : n;
        bus_write(s_fill, k * 3);
        total -= k;
    }
    lcd_end();
}

void lcd_fill_rect(int x, int y, int w, int h, uint16_t c)
{
    uint8_t p[3];
    lcd_565_to_rgb(c, p);
    lcd_fill_rect_rgb(x, y, w, h, p[0], p[1], p[2]);
}

void lcd_fill_screen(uint16_t c)
{
    lcd_fill_rect(0, 0, LCD_W, LCD_H, c);
}

void lcd_pixel(int x, int y, uint16_t c)
{
    if (x < 0 || y < 0 || x >= LCD_W || y >= LCD_H) {
        return;
    }
    uint8_t p[3];
    lcd_565_to_rgb(c, p);
    lcd_begin_window(x, y, 1, 1);
    bus_write(p, 3);
    lcd_end();
}

uint32_t lcd_spi_hz(void)
{
    return bus_actual_hz(BUS_LCD);
}
