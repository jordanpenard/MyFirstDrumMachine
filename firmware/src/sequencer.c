/*
 * sequencer.c — Core 0 mode state machine and UI logic.
 *
 * Owns: buttons, LEDs, mode switching, pattern editing.
 * Reads from Core 1: active_step (for LED playhead).
 * Writes to Core 1 via shared.h: track_patterns, note_trigger.
 */

#include "sequencer.h"
#include "shared.h"
#include "config.h"
#include "inputs.h"
#include "audio.h"

#include "pico/stdlib.h"
#include "hardware/gpio.h"

/* --- Modes --- */
static uint8_t current_mode = MODE_PLAY;

/* Selected instrument track (0 = kick, 1 = snare, 2 = hihat, 3 = clap) */
static uint8_t selected_track = INST_KICK;

/* LED outputs (one per step button) */
static const uint led_pins[NUM_BUTTONS] = LED_PINS;

/* Map button index -> instrument for play mode */
static const uint8_t button_to_inst[NUM_BUTTONS] = {
    INST_KICK, INST_SNARE, INST_HIHAT_CLOSED, INST_HIHAT_OPEN,
    INST_CLAP, INST_RIM,   INST_TOM_H,        INST_TOM_L,
};

/* Flash state for button press feedback */
static int8_t flash_button = -1;
static absolute_time_t flash_time = 0;

/* ------------------------------------------------------------------ */
/* LED helpers                                                        */
/* ------------------------------------------------------------------ */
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

    if (current_mode == MODE_PLAY) {
        /* Flash the last pressed button briefly */
        absolute_time_t now = get_absolute_time();
        if (flash_button >= 0 &&
            absolute_time_diff_us(flash_time, now) < 150000) {
            led_set((uint8_t)flash_button, true);
        }
        return;
    }

    /* MODE_SEQUENCE: show pattern for selected track + playhead */
    for (int i = 0; i < NUM_STEPS; i++) {
        if (track_patterns[selected_track][i]) {
            led_set((uint8_t)i, true);   /* dim: step is active */
        }
    }
    /* Playhead: bright flash on active step (from Core 1) */
    led_set(active_step, true);
}

/* ------------------------------------------------------------------ */
/* Mode logic                                                         */
/* ------------------------------------------------------------------ */
static void flash_button_led(uint8_t button_index) {
    flash_button = (int8_t)button_index;
    flash_time = get_absolute_time();
}

static void cycle_track(int8_t delta) {
    selected_track = (selected_track + delta + NUM_INSTRUMENTS) % NUM_INSTRUMENTS;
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

/* ------------------------------------------------------------------ */
/* Public update                                                      */
/* ------------------------------------------------------------------ */
uint8_t sequencer_update(void) {
    uint8_t button_presses;
    int8_t enc1_delta, enc2_delta;
    bool enc1_push, enc2_push;

    inputs_poll(&button_presses, &enc1_delta, &enc1_push, &enc2_delta, &enc2_push);

    /* --- Mode switching: encoder 1 push toggles modes --- */
    if (enc1_push) {
        current_mode = (current_mode == MODE_PLAY) ? MODE_SEQUENCE : MODE_PLAY;
        leds_all_off();
        flash_button = -1;
    }

    if (current_mode == MODE_PLAY) {
        /* --- Mode 1: Instrument play --- */
        for (int i = 0; i < NUM_BUTTONS; i++) {
            if (button_presses & (1u << i)) {
                note_trigger = button_to_inst[i];
                audio_trigger_voice(note_trigger);
                flash_button_led((uint8_t)i);
            }
        }
    } else {
        /* --- Mode 2: Step sequencer --- */
        if (enc1_delta > 0) {
            cycle_track(1);
        } else if (enc1_delta < 0) {
            cycle_track(-1);
        }

        for (int i = 0; i < NUM_BUTTONS; i++) {
            if (button_presses & (1u << i)) {
                toggle_step((uint8_t)i);
            }
        }

        /* Encoder 2 push: toggle sequencer run/stop */
        if (enc2_push) {
            sequencer_running = !sequencer_running;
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
