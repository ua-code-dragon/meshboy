#include "mode_button.h"
#include "config.h"
#include "core/settings.h"
#include "hardware/gpio.h"

static const uint8_t k_pins[] = CFG_MODE_PINS;
static bprobe_t s_b;
static uint32_t s_t;
static int s_phase, s_last = -1;
static uint16_t s_up;

void mbtn_init(uint8_t pin)
{
    const uint8_t n = sizeof(k_pins);
    for (int i = 0; i < s_b.n; i++) gpio_disable_pulls(s_b.p[i].gpio);
    bool known = false;
    for (uint8_t i = 0; i < n; i++) known |= k_pins[i] == pin;
    if (known) bp_init(&s_b, &pin, 1);
    else bp_init(&s_b, k_pins, n); /* a saved pin outside the list is not trusted */
    for (int i = 0; i < s_b.n; i++) {
        gpio_init(s_b.p[i].gpio); /* input */
        gpio_pull_up(s_b.p[i].gpio);
    }
    s_phase = 0;
}

bool mbtn_service(uint32_t now)
{
    if (now - s_t < 4) return false; /* time for the pulls to settle */
    s_t = now;
    bool hit = false;
    if (s_phase == 0) {
        s_up = 0;
        for (int i = 0; i < s_b.n; i++) {
            if (gpio_get(s_b.p[i].gpio)) s_up |= (uint16_t)(1u << i);
            gpio_pull_down(s_b.p[i].gpio);
        }
    } else {
        for (int i = 0; i < s_b.n; i++) {
            bool dn = gpio_get(s_b.p[i].gpio);
            if (bp_feed(&s_b, i, (s_up >> i) & 1u, dn, now)) {
                s_last = s_b.p[i].gpio;
                hit = true;
            }
            gpio_pull_up(s_b.p[i].gpio);
        }
    }
    s_phase ^= 1;
    return hit;
}

int mbtn_last_pin(void)
{
    return s_last;
}

const bprobe_t *mbtn_probe(void)
{
    return &s_b;
}
