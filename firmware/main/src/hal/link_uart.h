#ifndef LINK_UART_H
#define LINK_UART_H
/*
 * UART1 to the ThinkNode: interrupt-driven, ring buffers both ways.
 *
 * Back-power protection: an output pin that is high feeds an unpowered chip
 * through its input protection. So GP4 stays an input (high impedance) until
 * the radio holds GP5 high against our pull-down, which only a powered radio
 * with its serial module switched on does. When the radio goes quiet, GP4 is
 * released again.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t rx_bytes, tx_bytes, rx_ring_full, line_errors, ups, downs;
} link_stats_t;

void link_init(void);
bool link_service(uint32_t now_ms);   /* true when link_present() changed */
bool link_present(void);
size_t link_read(uint8_t *out, size_t cap);
bool link_write(const uint8_t *d, size_t n); /* false = no radio or ring full */
size_t link_tx_free(void);
const link_stats_t *link_stats(void);
/* Loopback test. WIRE: GP4 is connected to GP5 and driven although no radio is
 * seen, only with the ThinkNode wires removed. INTERNAL: inside the RP2040,
 * the pins stay as they are; tests the driver, not the pins. */
typedef enum { LOOP_OFF = 0, LOOP_WIRE, LOOP_INTERNAL } link_loop_t;
void link_loopback(link_loop_t mode);
#endif
