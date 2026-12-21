#include "boot_trace.h"
#include <stdio.h>
#include "board.h"
#include "config.h"
#include "hardware/gpio.h"
#include "hardware/structs/vreg_and_chip_reset.h"
#include "hardware/structs/watchdog.h"
#include "hardware/uart.h"
#include "pico/time.h"

void boot_trace_init(void)
{
    uart_init(DIAG_UART, CFG_DIAG_UART_BAUD);
    gpio_set_function(PIN_DIAG_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_DIAG_UART_RX, GPIO_FUNC_UART);
    char b[120];
    snprintf(b, sizeof(b), "\r\n[boot] main chip_reset=%08lx wd_reason=%08lx scratch4=%08lx t=%lu ms\r\n",
             (unsigned long)vreg_and_chip_reset_hw->chip_reset, (unsigned long)watchdog_hw->reason,
             (unsigned long)watchdog_hw->scratch[4], (unsigned long)(time_us_64() / 1000u));
    uart_puts(DIAG_UART, b);
}

void boot_trace(const char *stage)
{
    char b[64];
    snprintf(b, sizeof(b), "[boot] %s t=%lu ms\r\n", stage, (unsigned long)(time_us_64() / 1000u));
    uart_puts(DIAG_UART, b);
    uart_tx_wait_blocking(DIAG_UART); /* the line is out even if the next step hangs */
}
