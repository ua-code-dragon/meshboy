#include "outputs.h"
#include "board.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "pico/stdlib.h"

#define BL_WRAP 4999u /* 125 MHz / 5000 = 25 kHz, inaudible */
static uint8_t s_bl_pct;
static bool s_buzz_on;
static uint64_t s_buzz_end_us;

void outputs_early_safe(void)
{
    gpio_init(PIN_BUZZER);
    gpio_put(PIN_BUZZER, 0);
    gpio_set_dir(PIN_BUZZER, GPIO_OUT);
    gpio_init(PIN_LCD_BL);
    gpio_put(PIN_LCD_BL, 0); /* backlight off until the LCD is initialised */
    gpio_set_dir(PIN_LCD_BL, GPIO_OUT);
}

void backlight_init(void)
{
    uint slice = pwm_gpio_to_slice_num(PIN_LCD_BL);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / (25000.0f * (BL_WRAP + 1)));
    pwm_config_set_wrap(&c, BL_WRAP);
    pwm_init(slice, &c, true);
    pwm_set_gpio_level(PIN_LCD_BL, 0);
    gpio_set_function(PIN_LCD_BL, GPIO_FUNC_PWM);
}

void backlight_set_pct(uint8_t pct)
{
    if (pct > 100) pct = 100;
    s_bl_pct = pct;
    /* level > wrap gives a constant high output (vendor: digitalWrite HIGH) */
    uint32_t level = (pct >= 100) ? BL_WRAP + 1u : (BL_WRAP + 1u) * pct / 100u;
    pwm_set_gpio_level(PIN_LCD_BL, (uint16_t)level);
}

uint8_t backlight_get_pct(void)
{
    return s_bl_pct;
}

void buzzer_init(void)
{
    gpio_put(PIN_BUZZER, 0);
    s_buzz_on = false;
}

void buzzer_beep(uint32_t freq_hz, uint32_t ms)
{
    if (freq_hz < 100 || freq_hz > 10000 || ms == 0) {
        return;
    }
    uint slice = pwm_gpio_to_slice_num(PIN_BUZZER);
    float div = 16.0f;
    uint32_t wrap = (uint32_t)((float)clock_get_hz(clk_sys) / (div * (float)freq_hz)) - 1u;
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv(&c, div);
    pwm_config_set_wrap(&c, (uint16_t)wrap);
    pwm_init(slice, &c, false);
    pwm_set_gpio_level(PIN_BUZZER, (uint16_t)(wrap / 2u)); /* 50 % duty */
    gpio_set_function(PIN_BUZZER, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
    s_buzz_on = true;
    s_buzz_end_us = time_us_64() + (uint64_t)(ms > 2000 ? 2000 : ms) * 1000u;
}

void buzzer_service(void)
{
    if (s_buzz_on && time_us_64() >= s_buzz_end_us) {
        uint slice = pwm_gpio_to_slice_num(PIN_BUZZER);
        pwm_set_enabled(slice, false);
        gpio_init(PIN_BUZZER);
        gpio_put(PIN_BUZZER, 0);
        gpio_set_dir(PIN_BUZZER, GPIO_OUT);
        s_buzz_on = false;
    }
}

bool buzzer_active(void)
{
    return s_buzz_on;
}
