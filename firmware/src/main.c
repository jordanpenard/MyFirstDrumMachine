/*
 * main.c — Core 0 entry point.
 *
 * Initialises hardware, spawns the Core 1 audio daemon, then runs the
 * main UI loop: poll inputs, update sequencer state, refresh LEDs/display.
 */

#include "config.h"
#include "shared.h"
#include "audio.h"
#include "inputs.h"
#include "sequencer.h"
#include "display.h"

#include "pico/stdlib.h"
#include "pico/multicore.h"

int main(void) {
    /* Initialise inputs (buttons, encoders) */
    inputs_init();

    /* Initialise display (stub for Phase 1) */
    display_init();

    /* --- Launch Core 1 audio daemon --- */
    multicore_launch_core1(audio_core1_entry);

    /* --- Main loop (Core 0) --- */
    uint32_t last_display_ms = 0;
    while (true) {
        /* Update sequencer mode state (reads inputs, writes shared state) */
        uint8_t mode = sequencer_update();
        uint8_t track = sequencer_get_selected_track();

        /* Update display at ~10 fps (stub for Phase 1) */
        uint32_t now = to_ms_since_boot(get_absolute_time());
        if (now - last_display_ms >= 100) {
            last_display_ms = now;
            display_update(mode, track, active_step, track_patterns);
        }

        /* Small yield */
        sleep_ms(1);
    }

    return 0;
}
