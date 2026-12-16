#ifndef SHARED_H
#define SHARED_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

#define EVENT_QUEUE_SIZE 32

/*
 * Cross-core shared state.
 *
 * Core 0 (UI/sequencer) writes:
 *   track_patterns     - edited in sequencer mode
 *   note_event_queue   - thread-safe SPSC ring buffer for pad triggers
 *   bpm                - configurable later via menus
 *   sequencer_running  - controlled by sequencer state machine (Core 0 mode)
 *
 * Core 1 (audio) writes:
 *   active_step        - playhead position
 *
 * Both cores access the same SRAM, so globals are shared.
 * Core 0 owns pattern edits and playback state; Core 1 owns the step clock and audio rendering.
 * One-directional ownership per variable avoids races.
 */

/* Track patterns: each instrument has 8 steps (on/off) */
extern volatile uint8_t track_patterns[NUM_INSTRUMENTS][NUM_STEPS];

/* Single-producer / single-consumer note trigger event queue */
extern volatile int8_t note_event_queue[EVENT_QUEUE_SIZE];
extern volatile uint8_t note_event_head;
extern volatile uint8_t note_event_tail;

/* BPM (Core 0 writes; Core 1 reads for step timing) */
extern volatile uint16_t bpm;

/* Active step position (Core 1 writes; Core 0 reads for LED playhead) */
extern volatile uint8_t active_step;

/* Active instrument collection / kit (Core 0 writes; Core 0 & 1 read) */
extern volatile uint8_t active_collection;

/* Whether the sequencer is currently running (controlled by sequencer state machine) */
extern volatile bool sequencer_running;

void audio_trigger_voice(uint8_t instrument);
bool audio_pop_trigger(int8_t *instrument);

#endif /* SHARED_H */