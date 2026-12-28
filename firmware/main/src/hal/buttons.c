#include "buttons.h"
#include "config.h"
#include "core/debounce.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include "pico/time.h"

#define PERIOD_MS 5

static const uint8_t k_pin[BTN_COUNT] = {CFG_BTN_A, CFG_BTN_B, CFG_BTN_MODE};
static dbtn_t s_b[BTN_COUNT]; /* written by the timer only */
static volatile uint32_t s_sim_ms[BTN_COUNT];
static repeating_timer_t s_timer;

static bool sample(repeating_timer_t *t)
{
    (void)t;
    uint64_t now = time_us_64();
    for (int i = 0; i < BTN_COUNT; i++) {
        bool sim = s_sim_ms[i] > 0;
        if (sim) s_sim_ms[i] -= PERIOD_MS;
        dbtn_update(&s_b[i], sim || !gpio_get(k_pin[i]), now);
    }
    return true;
}

void buttons_init(void)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        gpio_init(k_pin[i]); /* input */
        gpio_pull_up(k_pin[i]);
        dbtn_init(&s_b[i], CFG_DBTN_DEBOUNCE_MS, 0, 0);
    }
    busy_wait_us(50); /* the pull-ups charge the wires before the first reading */
    add_repeating_timer_ms(-PERIOD_MS, sample, NULL, &s_timer);
}

/* The timer may run between any two instructions: each value is read once */
bool button_down(btn_id_t b)
{
    return *(volatile bool *)&s_b[b].stable;
}

uint32_t button_presses(btn_id_t b)
{
    return *(volatile uint32_t *)&s_b[b].presses;
}

uint8_t button_pin(btn_id_t b)
{
    return k_pin[b];
}

const char *button_name(btn_id_t b)
{
    static const char *const k[BTN_COUNT] = {"A", "B", "MODE"};
    return (unsigned)b < BTN_COUNT ? k[b] : "?";
}

void button_simulate(btn_id_t b)
{
    s_sim_ms[b] = 120;
}

pin_wire_t pin_probe(uint8_t gpio)
{
    gpio_init(gpio); /* input */
    gpio_pull_up(gpio);
    busy_wait_us(50);
    bool up = gpio_get(gpio);
    gpio_pull_down(gpio);
    busy_wait_us(50);
    bool down = gpio_get(gpio); /* the pull-down stays, as after a reset */
    return !up ? PIN_GND : down ? PIN_3V3 : PIN_OPEN;
}
