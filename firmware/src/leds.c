
#include "leds.h"
#include "config.h"

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"


static uint8_t base_mask = 0;
static uint8_t flash_mask = 0;
static uint64_t flash_until[LED_COUNT] = {0};

void led_init(void) {
    for (int i = 0; i < LED_COUNT; i++) {
        gpio_init(LED_GPIO_BASE + i);
        gpio_set_dir(LED_GPIO_BASE + i, GPIO_OUT);
    }

    gpio_put_masked(LED_GPIO_MASK, 0);
}

void led_set_base_mask(uint8_t mask) {
    base_mask = mask;
}

void led_flash(uint8_t led, uint32_t duration_ms) {
    if (led >= LED_COUNT)
        return;

    flash_until[led] = time_us_64() + duration_ms*1000;
}

void led_toggle(uint8_t led) {
    base_mask ^= (1u << led);
}

void led_update(void) {
    uint64_t now = time_us_64();

    uint8_t new_flash_mask = 0;

    for (int i = 0; i < LED_COUNT; i++) {
        if (now < flash_until[i]) {
            new_flash_mask |= (1u << i);
        }
    }

    flash_mask = new_flash_mask;

    uint8_t output = base_mask ^ flash_mask;

    gpio_put_masked(
        LED_GPIO_MASK,
        (uint32_t)output << LED_GPIO_BASE
    );
}
