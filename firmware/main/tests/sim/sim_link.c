/* SIMULATED hardware of the main firmware: UART line, core 1, flash records.
 * Everything else comes from crowpanel_diag/tests/sim/sim_hal.c. */
#include <string.h>
#include "fakeradio.h"
#include "hal/link_uart.h"
#include "hal/persist.h"
#include "hal/worker.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include "sim.h"

int g_wire[30], g_pull[30];
repeating_timer_t *g_timer;
fradio_t *g_radio;             /* our ThinkNode */
bool g_loop_wire;              /* GP4 connected to GP5 */
static uint8_t s_rx[65536];
static size_t s_h, s_t;
static bool s_present, s_loop;
static link_stats_t s_st;

static void push(const uint8_t *d, size_t n)
{
    for (size_t i = 0; i < n; i++) s_rx[s_h++ % sizeof(s_rx)] = d[i];
}
void sim_uart_rx(void *ctx, const uint8_t *d, size_t n) { (void)ctx; if (!s_loop) push(d, n); }

void link_init(void) {}
bool link_present(void) { return s_present; }
bool link_service(uint32_t ms)
{
    (void)ms;
    bool on = g_radio && g_radio->powered && g_radio->serial_on && !s_loop;
    if (on == s_present) return false;
    s_present = on;
    if (on) s_st.ups++; else s_st.downs++;
    return true;
}
size_t link_read(uint8_t *out, size_t cap)
{
    size_t n = 0;
    while (n < cap && s_t != s_h) out[n++] = s_rx[s_t++ % sizeof(s_rx)];
    s_st.rx_bytes += (uint32_t)n;
    return n;
}
bool link_write(const uint8_t *d, size_t n)
{
    if (s_loop) { if (g_loop_wire) push(d, n); return true; }
    if (!s_present) return false;
    s_st.tx_bytes += (uint32_t)n;
    fr_write(g_radio, d, n);
    return true;
}
size_t link_tx_free(void) { return s_loop ? (s_h - s_t < 1024 ? 1024 - (s_h - s_t) : 0) : 1024; }
const link_stats_t *link_stats(void) { return &s_st; }
void link_loopback(link_loop_t m) { s_loop = m != LOOP_OFF; s_t = s_h; s_present = false; }

/* core 1: the job runs at once */
unsigned ck_core(void);
unsigned ck_core(void) { return 0; }
void worker_init(void) {}
unsigned worker_stack_free(void) { return 0; }
bool worker_busy(void) { return false; }
void *g_worker_arg;            /* the last job: docs_screens.c reads the checkers program's move */
bool worker_run(void (*fn)(void *), void *arg) { g_worker_arg = arg; fn(arg); return true; }

/* flash records, one slot more than in the diagnostic simulator */
static struct { int used; uint32_t magic; uint16_t ver; size_t size; uint8_t d[4096]; } s_slot[6];
uint32_t g_saves;
persist_status_t persist_load(persist_slot_t s, uint32_t magic, uint16_t ver, void *out, size_t size, uint32_t *seq)
{
    if (!s_slot[s].used) return PERSIST_EMPTY;
    if (s_slot[s].magic != magic || s_slot[s].size != size) return PERSIST_CORRUPT;
    if (s_slot[s].ver != ver) return PERSIST_WRONG_VERSION;
    memcpy(out, s_slot[s].d, size);
    if (seq) *seq = 1;
    return PERSIST_OK;
}
persist_status_t persist_save(persist_slot_t s, uint32_t magic, uint16_t ver, const void *d, size_t size)
{
    s_slot[s].used = 1; s_slot[s].magic = magic; s_slot[s].ver = ver; s_slot[s].size = size;
    memcpy(s_slot[s].d, d, size);
    g_saves++;
    return PERSIST_OK;
}
persist_status_t persist_erase(persist_slot_t s) { s_slot[s].used = 0; return PERSIST_OK; }
const char *persist_status_name(persist_status_t s) { return s == PERSIST_OK ? "OK" : "other"; }
uint32_t persist_slot_offset(persist_slot_t s) { return 0x200000u - ((uint32_t)s + 1u) * 4096u; }

#include "hal/boot_guard.h"
volatile uint32_t g_usb_stale;
void guard_planned(void) {}
boot_step_t guard_last_stop(unsigned *t) { *t = 0; return BS_NONE; }
const char *guard_step_name(boot_step_t s) { (void)s; return "none"; }
void guard_test(boot_step_t s) { (void)s; }
guard_place_t guard_place(void) { return (guard_place_t){0}; }
