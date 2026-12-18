/*
 * inputs.c — Core 0 input handling, mode state machine, pattern editing & LED control.
 *
 * Owns: buttons, LEDs, mode switching, pattern editing.
 * Reads from Core 1: active_step (for LED playhead).
 * Writes to Core 1 via shared.h: track_patterns, note_event_queue, sequencer_running.
 */

#include "inputs.h"
#include "shared.h"
#include "config.h"
#include "audio.h"
#include "samples.h"

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"

static const uint button_pins[NUM_BUTTONS] = BUTTON_PINS;
static const uint led_pins[NUM_BUTTONS]    = LED_PINS;

/* Button state: last raw reading, debounce timestamp */
static bool button_state[NUM_BUTTONS];
static absolute_time_t button_debounce_time[NUM_BUTTONS];

/* Menu button state */
static bool menu_state = true; /* released (pull-up) */
static absolute_time_t menu_debounce_time = 0;
static absolute_time_t menu_press_time = 0;
static bool menu_is_pressed = false;
static bool menu_long_fired = false;

/* --- Mode & Track state --- */
static uint8_t current_mode = MODE_PLAY;
static uint8_t selected_track = INST_KICK;

/* Map button index -> instrument for play mode */
static const uint8_t button_to_inst[NUM_BUTTONS] = {
    INST_KICK, INST_SNARE, INST_HIHAT_CLOSED, INST_HIHAT_OPEN,
    INST_CLAP, INST_RIM,   INST_TOM_H,        INST_TOM_L,
};

static void led_set(uint8_t index, bool on) {
    if (index < NUM_BUTTONS) {
        gpio_put(led_pins[index], on ? 1 : 0);
    }
}

static void leds_all_off(void) {
    for (int i = 0; i < NUM_BUTTONS; i++) {
        gpio_put(led_pins[i], 0);
    }
}

static void leds_update(void) {
    leds_all_off();

    if (current_mode == MODE_SEQUENCE) {
        /* MODE_SEQUENCE: show pattern for selected track + playhead */
        for (int i = 0; i < NUM_STEPS; i++) {
            if (track_patterns[selected_track][i]) {
                led_set((uint8_t)i, true);   /* step is active */
            }
        }
        /* Playhead: bright flash on active step (from Core 1) */
        led_set(active_step, true);
    }
}

static void cycle_track(int8_t delta) {
    selected_track = (selected_track + delta + NUM_INSTRUMENTS) % NUM_INSTRUMENTS;
}

static void cycle_instrument_set(int8_t delta) {
    active_collection = (active_collection + delta + NUM_COLLECTIONS) % NUM_COLLECTIONS;
}

static void toggle_step(uint8_t step_index) {
    /* Atomic swap: replace the row so Core 1 sees a consistent pattern */
    uint8_t new_pattern[NUM_STEPS];
    for (int i = 0; i < NUM_STEPS; i++) {
        new_pattern[i] = track_patterns[selected_track][i];
    }
    new_pattern[step_index] = !new_pattern[step_index];
    for (int i = 0; i < NUM_STEPS; i++) {
        track_patterns[selected_track][i] = new_pattern[i];
    }
}

void inputs_init(void) {
    /* Initialise 8 beat buttons as inputs with pull-ups */
    for (int i = 0; i < NUM_BUTTONS; i++) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
        button_state[i] = true;   /* released */
        button_debounce_time[i] = get_absolute_time();

        /* Initialise step LEDs as outputs */
        gpio_init(led_pins[i]);
        gpio_set_dir(led_pins[i], GPIO_OUT);
        gpio_put(led_pins[i], 0);
    }

    /* Initialise menu button */
    gpio_init(MENU_BTN);
    gpio_set_dir(MENU_BTN, GPIO_IN);
    gpio_pull_up(MENU_BTN);
    menu_state = true;
    menu_debounce_time = get_absolute_time();
}

uint8_t inputs_update(void) {
    uint8_t button_presses = 0;
    bool menu_short = false;
    bool menu_long = false;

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
                    button_presses |= (1u << i);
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
                        menu_short = true;
                    }
                }
                menu_is_pressed = false;
            }
        }
    } else if (menu_is_pressed && !menu_long_fired) {
        if (absolute_time_diff_us(menu_press_time, now) >= 600000) {
            /* Long press detected (>= 600ms) */
            menu_long = true;
            menu_long_fired = true;
        }
    }

    /* --- Mode switching: menu button long press toggles modes --- */
    if (menu_long) {
        current_mode = (current_mode == MODE_PLAY) ? MODE_SEQUENCE : MODE_PLAY;
        sequencer_running = (current_mode == MODE_SEQUENCE);
        leds_all_off();
    }

    if (current_mode == MODE_PLAY) {
        /* --- Mode 1: Instrument play --- */
        /* Short press on menu button cycles instrument set */
        if (menu_short) {
            cycle_instrument_set(1);
        }

        for (int i = 0; i < NUM_BUTTONS; i++) {
            if (button_presses & (1u << i)) {
                audio_trigger_voice(button_to_inst[i]);
            }
        }
    } else {
        /* --- Mode 2: Step sequencer --- */
        /* Short press on menu button cycles instrument track */
        if (menu_short) {
            cycle_track(1);
        }

        for (int i = 0; i < NUM_BUTTONS; i++) {
            if (button_presses & (1u << i)) {
                toggle_step((uint8_t)i);
            }
        }
    }

    leds_update();

    return current_mode;
}

uint8_t sequencer_get_mode(void) {
    return current_mode;
}

uint8_t sequencer_get_selected_track(void) {
    return selected_track;
}

