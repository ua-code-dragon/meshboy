#include "touch_xpt2046.h"
#include "board.h"
#include "hardware/gpio.h"
#include "spi_bus.h"

void touch_init(void)
{
    gpio_init(PIN_TOUCH_IRQ);
    gpio_set_dir(PIN_TOUCH_IRQ, GPIO_IN); /* external 10K pull-up R105 */
}

bool touch_penirq_low(void)
{
    return !gpio_get(PIN_TOUCH_IRQ);
}

uint16_t touch_read_z(void)
{
    bus_acquire(BUS_TOUCH);
    /* Sequence of TFT_eSPI getTouchRawZ():
     *   transfer(0xb0); tz += transfer16(0xc0) >> 3; tz -= transfer16(0x00) >> 3; */
    int32_t tz = 0xFFF;
    /* transfer16(v) clocks the high byte first: 0x00 then 0xC0 */
    bus_xfer(0xB0);
    uint16_t a = (uint16_t)(bus_xfer(0x00) << 8);
    a |= bus_xfer(0xC0);
    tz += a >> 3;
    uint16_t b = (uint16_t)(bus_xfer(0x00) << 8);
    b |= bus_xfer(0x00);
    tz -= b >> 3;
    bus_release(BUS_TOUCH);
    if (tz == 4095 || tz < 0) {
        tz = 0;
    }
    return (uint16_t)tz;
}

/* TFT_eSPI getTouchRaw(): 4 conversions each, keep the last. */
static void read_xy_locked(uint16_t *x, uint16_t *y)
{
    uint16_t t;
    bus_xfer(0xD0);
    bus_xfer(0);
    bus_xfer(0xD0);
    bus_xfer(0);
    bus_xfer(0xD0);
    bus_xfer(0);
    bus_xfer(0xD0);
    t = (uint16_t)(bus_xfer(0) << 5);
    t |= 0x1F & (bus_xfer(0x90) >> 3);
    *x = t;
    bus_xfer(0);
    bus_xfer(0x90);
    bus_xfer(0);
    bus_xfer(0x90);
    bus_xfer(0);
    bus_xfer(0x90);
    t = (uint16_t)(bus_xfer(0) << 5);
    t |= 0x1F & (bus_xfer(0) >> 3);
    *y = t;
}

static uint16_t med3(uint16_t a, uint16_t b, uint16_t c)
{
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) { uint16_t t = b; b = c; c = t; }
    if (a > b) { uint16_t t = a; a = b; b = t; }
    return b;
}

void touch_read(touch_raw_t *out, uint16_t z_threshold, uint16_t spread_max)
{
    out->penirq_low = touch_penirq_low();
    out->z = touch_read_z();
    out->pressed = false;
    out->spread = 0;
    if (out->z <= z_threshold) {
        return;
    }
    uint16_t xs[3], ys[3];
    bus_acquire(BUS_TOUCH);
    for (int i = 0; i < 3; i++) {
        read_xy_locked(&xs[i], &ys[i]);
    }
    bus_release(BUS_TOUCH);
    /* pressure must still be present after the position samples */
    uint16_t z2 = touch_read_z();
    uint16_t mnx = xs[0], mxx = xs[0], mny = ys[0], mxy = ys[0];
    for (int i = 1; i < 3; i++) {
        if (xs[i] < mnx) mnx = xs[i];
        if (xs[i] > mxx) mxx = xs[i];
        if (ys[i] < mny) mny = ys[i];
        if (ys[i] > mxy) mxy = ys[i];
    }
    uint16_t sx = (uint16_t)(mxx - mnx), sy = (uint16_t)(mxy - mny);
    out->spread = sx > sy ? sx : sy;
    out->x = med3(xs[0], xs[1], xs[2]);
    out->y = med3(ys[0], ys[1], ys[2]);
    out->pressed = (z2 > z_threshold) && (out->spread <= spread_max);
}
