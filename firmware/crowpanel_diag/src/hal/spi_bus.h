#ifndef SPI_BUS_H
#define SPI_BUS_H
/*
 * Shared SPI1 bus (LCD + XPT2046 + microSD, see board.h). All three devices
 * use SPI mode 0, 8-bit, MSB first (vendor TFT_eSPI RP2040 port). The bus is
 * only used from the main loop (never from interrupts), so arbitration is a
 * simple ownership flag that catches nesting bugs.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef enum { BUS_LCD = 0, BUS_TOUCH, BUS_SD_SLOW, BUS_SD_FAST, BUS_NDEV } bus_dev_t;

void bus_init(void);
/* Select clock for dev and assert its chip select (SD: CS is driven by the SD
 * driver itself because it needs clocks with CS high). */
void bus_acquire(bus_dev_t dev);
void bus_release(bus_dev_t dev);
uint32_t bus_actual_hz(bus_dev_t dev);
uint32_t bus_conflicts(void);
void bus_write(const uint8_t *src, size_t len);
void bus_read(uint8_t fill, uint8_t *dst, size_t len);
uint8_t bus_xfer(uint8_t out);
#endif
