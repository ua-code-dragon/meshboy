#include "spi_bus.h"
#include "board.h"
#include "config.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"

static const uint32_t k_req_hz[BUS_NDEV] = {
    [BUS_LCD] = CFG_LCD_SPI_HZ,
    [BUS_TOUCH] = CFG_TOUCH_SPI_HZ,
    [BUS_SD_SLOW] = CFG_SD_INIT_HZ,
    [BUS_SD_FAST] = CFG_SD_FAST_HZ,
};
static uint32_t s_actual_hz[BUS_NDEV];
static int s_owner = -1;
static uint32_t s_conflicts;
static uint32_t s_cur_hz;

static void cs_init(uint pin)
{
    gpio_init(pin);
    gpio_put(pin, 1);
    gpio_set_dir(pin, GPIO_OUT);
}

void bus_init(void)
{
    /* Deselect every device before the first clock edge. */
    cs_init(PIN_LCD_CS);
    cs_init(PIN_TOUCH_CS);
    cs_init(PIN_SD_CS);
    spi_init(BOARD_SPI_INST, CFG_SD_INIT_HZ);
    spi_set_format(BOARD_SPI_INST, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(PIN_SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SPI_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SPI_MISO, GPIO_FUNC_SPI);
    for (int d = 0; d < BUS_NDEV; d++) {
        s_actual_hz[d] = spi_set_baudrate(BOARD_SPI_INST, k_req_hz[d]);
    }
    s_cur_hz = spi_set_baudrate(BOARD_SPI_INST, CFG_SD_INIT_HZ);
}

void bus_acquire(bus_dev_t dev)
{
    if (s_owner >= 0) {
        s_conflicts++;
        bus_release((bus_dev_t)s_owner);
    }
    s_owner = (int)dev;
    if (s_cur_hz != s_actual_hz[dev]) {
        s_cur_hz = spi_set_baudrate(BOARD_SPI_INST, k_req_hz[dev]);
    }
    if (dev == BUS_LCD) {
        gpio_put(PIN_LCD_CS, 0);
    } else if (dev == BUS_TOUCH) {
        gpio_put(PIN_TOUCH_CS, 0);
    }
}

void bus_release(bus_dev_t dev)
{
    if (dev == BUS_LCD) {
        gpio_put(PIN_LCD_CS, 1);
    } else if (dev == BUS_TOUCH) {
        gpio_put(PIN_TOUCH_CS, 1);
    }
    s_owner = -1;
}

uint32_t bus_actual_hz(bus_dev_t dev)
{
    return (dev < BUS_NDEV) ? s_actual_hz[dev] : 0;
}

uint32_t bus_conflicts(void)
{
    return s_conflicts;
}

void bus_write(const uint8_t *src, size_t len)
{
    spi_write_blocking(BOARD_SPI_INST, src, len);
}

void bus_read(uint8_t fill, uint8_t *dst, size_t len)
{
    spi_read_blocking(BOARD_SPI_INST, fill, dst, len);
}

uint8_t bus_xfer(uint8_t out)
{
    uint8_t in = 0;
    spi_write_read_blocking(BOARD_SPI_INST, &out, &in, 1);
    return in;
}
