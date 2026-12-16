#ifndef INPUTS_H
#define INPUTS_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

/* Mode identifiers */
#define MODE_PLAY       0   /* instrument play mode: press button -> sound */
#define MODE_SEQUENCE   1   /* step sequencer mode */

/* Call once at startup to initialise inputs and LEDs. */
void inputs_init(void);

/* Call every main-loop iteration. Reads inputs, updates mode state,
 * edits track_patterns, drives LEDs. Returns current mode. */
uint8_t inputs_update(void);

/* Get current mode */
uint8_t sequencer_get_mode(void);

/* Get currently selected instrument track (0-NUM_INSTRUMENTS-1) */
uint8_t sequencer_get_selected_track(void);

#endif /* INPUTS_H */
