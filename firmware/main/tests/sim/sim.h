#ifndef SIM_H
#define SIM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "fakeradio.h"
extern fradio_t *g_radio;
extern bool g_loop_wire;
extern uint32_t g_saves;
void sim_uart_rx(void *ctx, const uint8_t *d, size_t n);
#endif
