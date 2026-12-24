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
#include "leds.h"
#include "display.h"

#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"

int main(void) {
    stdio_init_all();

    /* Initialise inputs and LEDs */
    inputs_init();
    led_init();

    /* Initialise display */
    display_init();

    /* Initialise playback state (Core 0 owns sequencer_running, defaults to false in play mode) */
    sequencer_running_set(false);

    #ifdef AUDIO_ON_CORE1
        /* --- Launch Core 1 audio daemon --- */
        multicore_launch_core1(audio_core1_entry);
    #else
        struct audio_buffer_pool *producer_pool = init_audio();
    #endif

    /* --- Main loop (Core 0) --- */
    uint32_t last_display_ms = 0;
    while (true) {
        /* Update inputs, mode state, pattern editing, and LEDs */
        uint8_t mode = inputs_update();
        uint8_t track = sequencer_get_selected_track();

        #ifndef AUDIO_ON_CORE1
            process_audio(producer_pool);
        #endif

#if AUDIO_DIAGNOSTICS_REPORT_MS > 0
        static uint32_t last_diag_ms = 0;
        uint32_t diag_now = to_ms_since_boot(get_absolute_time());
        if (diag_now - last_diag_ms >= AUDIO_DIAGNOSTICS_REPORT_MS) {
            last_diag_ms = diag_now;
            char diag_buf[256];
            audio_diagnostics_report(diag_buf, sizeof(diag_buf));
            printf("%s\n", diag_buf);
        }
#endif

        /* Poll display state at ~50 Hz for a responsive playhead;
         * display_update() itself skips all drawing/I2C when the
         * visible state has not changed. */
        uint32_t now = to_ms_since_boot(get_absolute_time());
        if (now - last_display_ms >= 20) {
            last_display_ms = now;
            display_update(mode, track, active_step_get(), track_pattern_get(track));
        }

#if MAIN_LOOP_SLEEP_US > 0
        /* Idle until the next poll; inputs/LEDs need ~1 ms resolution
         * at most, so this is invisible but saves substantial power
         * versus busy-polling. */
        sleep_us(MAIN_LOOP_SLEEP_US);
#endif
    }

    return 0;
}

