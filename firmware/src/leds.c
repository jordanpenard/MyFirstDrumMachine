/*
 * leds.c — LED driver, owned by Core 0.
 *
 * Core 0 owns the LED GPIOs and every piece of LED state below
 * (base_mask, flash_until, flash_mask). Nothing on Core 1 touches them.
 *
 * Flash requests arrive through lock-free single-producer/single-consumer
 * ring buffers, one per producing core:
 *
 *   - led_flash() is called from Core 1 (sequencer playhead, audio.c)
 *     and from Core 0 (play-mode button presses, inputs.c), so a single
 *     shared queue would have two producers. Routing each caller to its
 *     own queue by core number keeps every queue genuinely SPSC, with
 *     Core 0 as the only consumer of both.
 *   - The producer writes the event into its slot, then publishes it with
 *     a release-store to head. The consumer acquire-loads head before
 *     reading the slot, so the event contents are fully visible.
 *   - The consumer release-stores tail after reading a slot; the producer
 *     acquire-loads tail before reusing a slot, so a slot is never
 *     overwritten while Core 0 is still reading it.
 *   - head/tail are monotonically increasing counters (not wrapped
 *     indices), so full (head - tail == size) and empty (head == tail)
 *     are unambiguous, and unsigned wraparound after 2^32 requests is
 *     harmless because only the difference is used.
 *   - On overflow the request is dropped, never blocking the caller
 *     (important on the Core 1 audio path), and counted in `dropped`.
 *
 * Each event carries the absolute flash expiry time computed by the
 * producer, so flash timing stays anchored to the moment of the request
 * (e.g. the sequencer step) rather than to whenever Core 0 next polls.
 * The 64-bit timestamp travels by value through the queue, so there is
 * no shared 64-bit state for the cores to tear on.
 */

#include "leds.h"
#include "config.h"

#include <stdatomic.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "pico/platform.h"
#include "hardware/gpio.h"

/* ------------------------------------------------------------------ */
/* Flash request queues (one per producing core, consumed by Core 0)  */
/* ------------------------------------------------------------------ */

/* Must be a power of two. Requests are at most one per sequencer step
 * or button press and Core 0 drains every loop iteration, so 16 is
 * generous headroom. */
#define LED_FLASH_QUEUE_SIZE 16u
#define LED_FLASH_QUEUE_MASK (LED_FLASH_QUEUE_SIZE - 1u)

_Static_assert((LED_FLASH_QUEUE_SIZE & LED_FLASH_QUEUE_MASK) == 0,
               "LED_FLASH_QUEUE_SIZE must be a power of two");

typedef struct {
    uint64_t expiry_us; /* absolute time the flash ends */
    uint8_t led;
} led_flash_event_t;

typedef struct {
    _Atomic uint32_t head;    /* producer-owned publish counter */
    _Atomic uint32_t tail;    /* consumer-owned release counter */
    _Atomic uint32_t dropped; /* producer-written overflow counter */
    led_flash_event_t events[LED_FLASH_QUEUE_SIZE];
} led_flash_queue_t;

/* Statically zero-initialised: both queues start empty, and led_init()
 * runs on Core 0 before Core 1 is launched, so there is no startup race. */
static led_flash_queue_t flash_queues[2];

static bool flash_queue_push(led_flash_queue_t *queue,
                             const led_flash_event_t *event) {
    /* Only this core produces into this queue, so head is ours alone. */
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);

    if (head - tail >= LED_FLASH_QUEUE_SIZE) {
        atomic_fetch_add_explicit(&queue->dropped, 1u, memory_order_relaxed);
        return false;
    }

    queue->events[head & LED_FLASH_QUEUE_MASK] = *event;

    /* Release: the slot write above must be visible before head moves. */
    atomic_store_explicit(&queue->head, head + 1u, memory_order_release);
    return true;
}

static bool flash_queue_pop(led_flash_queue_t *queue,
                            led_flash_event_t *event) {
    /* Only Core 0 consumes, so tail is ours alone. */
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_acquire);

    if (head == tail) {
        return false;
    }

    *event = queue->events[tail & LED_FLASH_QUEUE_MASK];

    /* Release: the slot read above must finish before the producer is
     * allowed to reuse the slot. */
    atomic_store_explicit(&queue->tail, tail + 1u, memory_order_release);
    return true;
}

/* ------------------------------------------------------------------ */
/* LED state — Core 0 only                                            */
/* ------------------------------------------------------------------ */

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

    led_flash_event_t event = {
        .expiry_us = time_us_64() + (uint64_t)duration_ms * 1000u,
        .led = led,
    };

    /* Route by calling core so each queue keeps a single producer. */
    flash_queue_push(&flash_queues[get_core_num() & 1u], &event);
}

void led_toggle(uint8_t led) {
    if (led >= LED_COUNT)
        return;

    base_mask ^= (1u << led);
}

void led_update(void) {
    /* Consume flash requests from both cores. The two queues are
     * drained in core order, which is not necessarily request order,
     * so the later expiry wins: an older request drained second must
     * not shorten a newer flash for the same LED. */
    for (int core = 0; core < 2; core++) {
        led_flash_event_t event;
        while (flash_queue_pop(&flash_queues[core], &event)) {
            if (event.led < LED_COUNT &&
                event.expiry_us > flash_until[event.led]) {
                flash_until[event.led] = event.expiry_us;
            }
        }
    }

    uint64_t now = time_us_64();

    uint8_t new_flash_mask = 0;

    for (int i = 0; i < LED_COUNT; i++) {
        if (now < flash_until[i]) {
            new_flash_mask |= (1u << i);
        }
    }

    flash_mask = new_flash_mask;

    /* XOR gives the inverted flash: a lit LED goes dark, a dark LED
     * lights, and both return to the base state when the flash expires. */
    uint8_t output = base_mask ^ flash_mask;

    /* Only touch the GPIOs when the output actually changes. */
    static uint8_t last_output = 0;
    static bool last_output_valid = false;
    if (!last_output_valid || output != last_output) {
        gpio_put_masked(
            LED_GPIO_MASK,
            (uint32_t)output << LED_GPIO_BASE
        );
        last_output = output;
        last_output_valid = true;
    }
}

uint32_t led_flash_dropped_count(void) {
    return atomic_load_explicit(&flash_queues[0].dropped,
                                memory_order_relaxed) +
           atomic_load_explicit(&flash_queues[1].dropped,
                                memory_order_relaxed);
}
