

#include "config.h"

#include <stdint.h>


#define LED_GPIO_MASK \
    (((1u << LED_COUNT) - 1u) << LED_GPIO_BASE)

void led_init(void);
void led_set_base_mask(uint8_t mask);
void led_flash(uint8_t led, uint32_t duration_us);
void led_toggle(uint8_t led);
void led_update(void);
