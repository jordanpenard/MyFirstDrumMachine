#ifndef LEDS_H
#define LEDS_H

#include "config.h"

#include <stdint.h>


#define LED_GPIO_MASK \
    (((1u << LED_COUNT) - 1u) << LED_GPIO_BASE)

/*
 * LED ownership
 * -------------
 * Core 0 is the sole owner of the LED GPIOs and of all LED state
 * (base mask, flash timing, output mask). led_init(), led_set_base_mask(),
 * led_toggle() and led_update() must therefore only be called from Core 0.
 *
 * led_flash() is the exception: it may be called from either core. It does
 * not touch LED state or hardware; it only enqueues a flash request that
 * Core 0 consumes in led_update(). See leds.c for the synchronisation.
 */

/* Core 0 only. Call before launching Core 1. */
void led_init(void);

/* Core 0 only: set the steady-state LED mask (bit i = LED i lit). */
void led_set_base_mask(uint8_t mask);

/*
 * Request a flash of one LED for duration_ms milliseconds. Safe to call
 * from Core 0 or Core 1; never blocks. The LED is inverted relative to
 * the base mask for the duration, so an already-lit LED briefly goes dark.
 * If the request queue is full the request is dropped and counted (see
 * led_flash_dropped_count()).
 */
void led_flash(uint8_t led, uint32_t duration_ms);

/* Core 0 only: toggle one LED in the base mask. */
void led_toggle(uint8_t led);

/* Core 0 only: consume flash requests, expire flashes, drive the GPIOs. */
void led_update(void);

/* Diagnostic: total flash requests dropped because a queue was full. */
uint32_t led_flash_dropped_count(void);

#endif /* LEDS_H */
