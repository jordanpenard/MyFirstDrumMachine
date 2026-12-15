#ifndef SEQUENCER_H
#define SEQUENCER_H

#include <stdint.h>
#include "config.h"

/* Mode identifiers */
#define MODE_PLAY       0   /* instrument play mode: press button -> sound */
#define MODE_SEQUENCE   1   /* step sequencer mode */

/* Call every main-loop iteration. Reads inputs, updates mode state,
 * edits track_patterns, drives LEDs. Returns current mode. */
uint8_t sequencer_update(void);

/* Get current mode */
uint8_t sequencer_get_mode(void);

/* Get currently selected instrument track (0-NUM_INSTRUMENTS-1) */
uint8_t sequencer_get_selected_track(void);

#endif /* SEQUENCER_H */