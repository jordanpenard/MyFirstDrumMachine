/*
 * inputs.c — Core 0 input handling for 8 beat buttons + 1 menu button.
 *
 * Debounced buttons, short press / long press detection for menu button.
 */

#include "inputs.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

static const uint button_pins[NUM_BUTTONS] = BUTTON_PINS;

/* Button state: last raw reading, debounce timestamp */
static bool button_state[NUM_BUTTONS];
static absolute_time_t button_debounce_time[NUM_BUTTONS];

/* Menu button state */
static bool menu_state = true; /* released (pull-up) */
static absolute_time_t menu_debounce_time = 0;
static absolute_time_t menu_press_time = 0;
static bool menu_is_pressed = false;
static bool menu_long_fired = false;

void inputs_init(void) {
    /* Initialise 8 beat buttons as inputs with pull-ups */
    for (int i = 0; i < NUM_BUTTONS; i++) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
        button_state[i] = true;   /* released */
        button_debounce_time[i] = get_absolute_time();
    }

    /* Initialise menu button */
    gpio_init(MENU_BTN);
    gpio_set_dir(MENU_BTN, GPIO_IN);
    gpio_pull_up(MENU_BTN);
    menu_state = true;
    menu_debounce_time = get_absolute_time();
}

bool inputs_poll(uint8_t *button_presses, bool *menu_short, bool *menu_long) {
    bool any_event = false;
    *button_presses = 0;
    *menu_short = false;
    *menu_long = false;

    absolute_time_t now = get_absolute_time();

    /* --- Beat Buttons --- */
    for (int i = 0; i < NUM_BUTTONS; i++) {
        bool pressed = (gpio_get(button_pins[i]) == 0);  /* active low */
        bool was_pressed = !button_state[i];

        if (pressed != was_pressed) {
            if (absolute_time_diff_us(button_debounce_time[i], now) >= DEBOUNCE_MS * 1000) {
                button_state[i] = !pressed;
                button_debounce_time[i] = now;
                if (pressed) {
                    *button_presses |= (1u << i);
                    any_event = true;
                }
            }
        }
    }

    /* --- Menu Button (Short / Long press) --- */
    bool menu_pressed_raw = (gpio_get(MENU_BTN) == 0);
    bool menu_was_pressed = !menu_state;

    if (menu_pressed_raw != menu_was_pressed) {
        if (absolute_time_diff_us(menu_debounce_time, now) >= DEBOUNCE_MS * 1000) {
            menu_state = !menu_pressed_raw;
            menu_debounce_time = now;

            if (menu_pressed_raw) {
                menu_press_time = now;
                menu_is_pressed = true;
                menu_long_fired = false;
            } else {
                /* Released */
                if (menu_is_pressed && !menu_long_fired) {
                    if (absolute_time_diff_us(menu_press_time, now) < 600000) {
                        *menu_short = true;
                        any_event = true;
                    }
                }
                menu_is_pressed = false;
            }
        }
    } else if (menu_is_pressed && !menu_long_fired) {
        if (absolute_time_diff_us(menu_press_time, now) >= 600000) {
            /* Long press detected (>= 600ms) */
            *menu_long = true;
            menu_long_fired = true;
            any_event = true;
        }
    }

    return any_event;
}
