#ifndef SHARED_H
#define SHARED_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

/*
 * Cross-core shared state.
 *
 * Core 0 (UI/sequencer) writes:
 *   track_patterns   - edited in sequencer mode
 *   note_trigger     - fire-and-forget in play mode
 *   bpm              - configurable later via menus
 *
 * Core 1 (audio) writes:
 *   active_step          - playhead position
 *   sequencer_running    - owned by Core 1 clock
 *
 * Both cores access the same SRAM, so globals are shared.
 * Core 0 owns pattern edits; Core 1 owns the step clock.
 * One-directional ownership per variable avoids races.
 */

/* Track patterns: each instrument has 8 steps (on/off) */
extern volatile uint8_t track_patterns[NUM_INSTRUMENTS][NUM_STEPS];

/* Fire-and-forget note trigger for play mode (Core 0 writes, Core 1 consumes) */
extern volatile int8_t note_trigger;   /* -1 = none, 0-3 = instrument index */

/* BPM (Core 0 writes; Core 1 reads for step timing) */
extern volatile uint16_t bpm;

/* Active step position (Core 1 writes; Core 0 reads for LED playhead) */
extern volatile uint8_t active_step;

/* Whether the sequencer is currently running (Core 1 owns this) */
extern volatile bool sequencer_running;

#endif /* SHARED_H */