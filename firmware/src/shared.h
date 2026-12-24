#ifndef SHARED_H
#define SHARED_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "config.h"

#define EVENT_QUEUE_SIZE 32u /* power of two */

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

/*
 * Track patterns: one uint8_t bitmask per instrument, bit i = step i.
 *
 * Ownership: Core 0 is the only writer (pattern editing); Core 1 reads
 * a whole mask per step. The masks are _Atomic so a read always sees a
 * complete old or new pattern, never a torn mix — a plain uint8_t
 * read-modify-write would not guarantee that across cores. Relaxed
 * ordering is sufficient: the mask carries no other data with it.
 */
extern _Atomic uint8_t track_patterns[NUM_INSTRUMENTS];

/* Pure bitmask helpers (bounds-safe for any step index). */
static inline bool pattern_step_is_set(uint8_t mask, uint8_t step) {
    return step < NUM_STEPS && (mask & (uint8_t)(1u << step)) != 0;
}
static inline uint8_t pattern_toggle_step(uint8_t mask, uint8_t step) {
    return step < NUM_STEPS ? (uint8_t)(mask ^ (1u << step)) : mask;
}
static inline uint8_t pattern_set_step(uint8_t mask, uint8_t step) {
    return step < NUM_STEPS ? (uint8_t)(mask | (1u << step)) : mask;
}
static inline uint8_t pattern_clear_step(uint8_t mask, uint8_t step) {
    return step < NUM_STEPS ? (uint8_t)(mask & ~(1u << step)) : mask;
}
static inline uint8_t pattern_clear_all(void) { return 0; }
static inline uint8_t pattern_set_all(void) {
    return (uint8_t)((1u << NUM_STEPS) - 1u);
}

/* Cross-core accessors. track_pattern_toggle is Core 0 only (sole writer). */
static inline uint8_t track_pattern_get(uint8_t instrument) {
    return instrument < NUM_INSTRUMENTS
        ? atomic_load_explicit(&track_patterns[instrument],
                               memory_order_relaxed)
        : 0;
}
static inline void track_pattern_toggle(uint8_t instrument, uint8_t step) {
    if (instrument < NUM_INSTRUMENTS && step < NUM_STEPS) {
        atomic_fetch_xor_explicit(&track_patterns[instrument],
                                  (uint8_t)(1u << step),
                                  memory_order_relaxed);
    }
}

/* Note trigger queue state is private to shared.c; use the
 * audio_trigger_voice()/audio_pop_trigger() API below. */

/*
 * Cross-core scalar state. Each variable has a single writer core
 * (noted below); the other core reads. They are _Atomic — volatile
 * alone provides no synchronisation under the C memory model — with
 * relaxed ordering, which is sufficient because each value is
 * independent and carries no other data with it. Always use the
 * accessors, never the variables directly.
 */
extern _Atomic uint16_t bpm;              /* writer: Core 0 */
extern _Atomic uint8_t active_step;       /* writer: Core 1 */
extern _Atomic uint8_t active_collection; /* writer: Core 0 */
extern _Atomic bool sequencer_running;    /* writer: Core 0 */

#define SHARED_ACCESSOR(name, type)                                     \
    static inline type name##_get(void) {                               \
        return atomic_load_explicit(&name, memory_order_relaxed);       \
    }                                                                   \
    static inline void name##_set(type value) {                         \
        atomic_store_explicit(&name, value, memory_order_relaxed);      \
    }
SHARED_ACCESSOR(bpm, uint16_t)
SHARED_ACCESSOR(active_step, uint8_t)
SHARED_ACCESSOR(active_collection, uint8_t)
SHARED_ACCESSOR(sequencer_running, bool)
#undef SHARED_ACCESSOR

/*
 * Note trigger queue: genuinely single-producer/single-consumer.
 * Producer is Core 0 only (inputs.c button handling); consumer is the
 * audio loop (Core 1, or Core 0 in single-core builds). Do not call
 * audio_trigger_voice() from Core 1 or an ISR without revisiting this.
 *
 * Queue-full policy: drop the newest trigger and count it; the
 * producer never blocks.
 */
void audio_trigger_voice(uint8_t instrument);
bool audio_pop_trigger(int8_t *instrument);

/* Diagnostics (safe to read from either core). */
uint32_t audio_trigger_dropped_count(void);
uint32_t audio_trigger_queue_high_water(void);

#endif /* SHARED_H */