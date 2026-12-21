#include "link_uart.h"
#include "config.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/uart.h"

#define RX_RING 8192u /* 0.7 s at 115200 baud: longer than any screen redraw */
#define TX_RING 1024u

static uint8_t s_rx[RX_RING], s_tx[TX_RING];
static volatile uint32_t s_rxh, s_rxt, s_txh, s_txt;
static link_stats_t s_st;
static bool s_present;
static link_loop_t s_loop;
static uint32_t s_t_high, s_t_low, s_low_run;

static void __not_in_flash_func(on_irq)(void)
{
    uart_hw_t *u = uart_get_hw(CFG_LINK_UART);
    while (!(u->fr & UART_UARTFR_RXFE_BITS)) {
        uint32_t d = u->dr;
        if (d & (UART_UARTDR_FE_BITS | UART_UARTDR_BE_BITS | UART_UARTDR_OE_BITS)) {
            s_st.line_errors++;
            if (!(d & UART_UARTDR_OE_BITS)) continue; /* the byte itself is wrong */
        }
        if (s_rxh - s_rxt < RX_RING) s_rx[s_rxh++ % RX_RING] = (uint8_t)d;
        else s_st.rx_ring_full++;
    }
    while (s_txt != s_txh && !(u->fr & UART_UARTFR_TXFF_BITS)) u->dr = s_tx[s_txt++ % TX_RING];
    if (s_txt == s_txh) hw_clear_bits(&u->imsc, UART_UARTIMSC_TXIM_BITS);
    u->icr = UART_UARTICR_RXIC_BITS | UART_UARTICR_RTIC_BITS | UART_UARTICR_FEIC_BITS |
             UART_UARTICR_BEIC_BITS | UART_UARTICR_OEIC_BITS;
}

static void drive_tx(bool on)
{
    if (on) {
        gpio_set_function(CFG_LINK_TX, GPIO_FUNC_UART);
    } else {
        gpio_init(CFG_LINK_TX); /* input, output driver off */
        gpio_disable_pulls(CFG_LINK_TX);
    }
}

void link_init(void)
{
    drive_tx(false);
    uart_init(CFG_LINK_UART, CFG_LINK_BAUD);
    uart_set_format(CFG_LINK_UART, 8, 1, UART_PARITY_NONE);
    gpio_set_function(CFG_LINK_RX, GPIO_FUNC_UART);
    gpio_pull_down(CFG_LINK_RX);
    irq_set_exclusive_handler(UART1_IRQ, on_irq);
    irq_set_enabled(UART1_IRQ, true);
    uart_set_irq_enables(CFG_LINK_UART, true, false);
}

bool link_present(void)
{
    return s_present;
}

static void set_present(bool on)
{
    s_present = on;
    uint32_t irq = save_and_disable_interrupts();
    s_txt = s_txh; /* nothing old is sent to a radio that has just appeared */
    restore_interrupts(irq);
    drive_tx(on || s_loop == LOOP_WIRE);
    if (on) s_st.ups++;
    else s_st.downs++;
}

bool link_service(uint32_t now)
{
    if (gpio_get(CFG_LINK_RX)) {
        s_t_high = now;
        s_low_run = 0;
    } else {
        s_t_low = now;
        s_low_run++;
    }
    if (s_loop) return false;
    if (!s_present && s_low_run == 0 && now - s_t_low > CFG_LINK_UP_MS) {
        set_present(true);
        return true;
    }
    /* several samples as well as time: the main loop may have been busy */
    if (s_present && s_low_run > 20 && now - s_t_high > CFG_LINK_DOWN_MS) {
        set_present(false);
        return true;
    }
    return false;
}

void link_loopback(link_loop_t mode)
{
    if (mode && s_present) set_present(false);
    s_loop = mode;
    drive_tx(mode == LOOP_WIRE);
    if (mode == LOOP_INTERNAL) hw_set_bits(&uart_get_hw(CFG_LINK_UART)->cr, UART_UARTCR_LBE_BITS);
    else hw_clear_bits(&uart_get_hw(CFG_LINK_UART)->cr, UART_UARTCR_LBE_BITS);
    s_rxt = s_rxh;
    s_t_low = s_t_high;
}

size_t link_read(uint8_t *out, size_t cap)
{
    size_t n = 0;
    while (n < cap && s_rxt != s_rxh) out[n++] = s_rx[s_rxt++ % RX_RING];
    s_st.rx_bytes += (uint32_t)n;
    return n;
}

size_t link_tx_free(void)
{
    return TX_RING - (s_txh - s_txt);
}

bool link_write(const uint8_t *d, size_t n)
{
    if ((!s_present && !s_loop) || n > link_tx_free()) return false;
    for (size_t i = 0; i < n; i++) s_tx[(s_txh + i) % TX_RING] = d[i];
    uart_hw_t *u = uart_get_hw(CFG_LINK_UART);
    uint32_t irq = save_and_disable_interrupts();
    s_txh += (uint32_t)n;
    /* the interrupt comes on the way down through the FIFO level: fill it first */
    while (s_txt != s_txh && !(u->fr & UART_UARTFR_TXFF_BITS)) u->dr = s_tx[s_txt++ % TX_RING];
    if (s_txt != s_txh) hw_set_bits(&u->imsc, UART_UARTIMSC_TXIM_BITS);
    restore_interrupts(irq);
    s_st.tx_bytes += (uint32_t)n;
    return true;
}

const link_stats_t *link_stats(void)
{
    return &s_st;
}
