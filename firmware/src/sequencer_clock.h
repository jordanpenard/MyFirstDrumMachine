#ifndef SEQUENCER_CLOCK_H
#define SEQUENCER_CLOCK_H

/*
 * sequencer_clock.h — deadline-based eighth-note step scheduler.
 *
 * Pure logic with no hardware dependencies, so it can be unit-tested on
 * a host. The caller (Core 1 audio loop) polls with the current
 * microsecond timestamp; poll returns true exactly once per step that
 * should be played.
 *
 * Timing model:
 *   - Steps are scheduled against an absolute deadline that advances by
 *     the step interval each step, never reset to "now", so processing
 *     jitter does not accumulate into tempo drift.
 *   - The interval is 30,000,000 / BPM microseconds (eighth notes),
 *     computed with a remainder accumulator so rounding error does not
 *     accumulate either (e.g. 90 BPM = 333333.33... us alternates
 *     333333/333334 instead of drifting).
 *   - Missed-step policy: if polling is delayed by more than one
 *     interval, stale steps are skipped (counted in missed_steps) and
 *     only the most recently due step is played. No burst of catch-up
 *     triggers.
 *   - BPM is sampled when a step is scheduled; a BPM change therefore
 *     takes effect from the next step boundary, never retroactively
 *     moving an already-scheduled deadline earlier or later.
 *   - Starting always plays step 0 first, immediately.
 */

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

#define SEQUENCER_BPM_MIN 20u
#define SEQUENCER_BPM_MAX 300u

typedef struct {
    uint64_t next_deadline_us;
    uint32_t interval_remainder;
    uint32_t missed_steps;
    uint32_t max_lateness_us;
    uint16_t last_bpm;
    uint8_t next_step;
    bool running;
} sequencer_clock_t;

static inline uint16_t sequencer_clock_clamp_bpm(uint16_t bpm) {
    if (bpm < SEQUENCER_BPM_MIN) return SEQUENCER_BPM_MIN;
    if (bpm > SEQUENCER_BPM_MAX) return SEQUENCER_BPM_MAX;
    return bpm;
}

/*
 * Exact elapsed time of k eighth-note steps, given the current
 * remainder state. Each step interval is
 * floor((30,000,000 + remainder) / BPM) with the remainder carried
 * forward; the sum over k steps telescopes to
 * floor((k * 30,000,000 + remainder) / BPM), so catch-up after a
 * delayed poll advances the deadline by exactly what stepping one
 * step at a time would have — no drift, even when skipping.
 */
static inline uint64_t sequencer_clock_elapsed_us(
    const sequencer_clock_t *clock, uint16_t bpm, uint64_t steps) {
    return (steps * 30000000ull + clock->interval_remainder) / bpm;
}

/* Advance deadline and remainder state by k steps. */
static inline void sequencer_clock_advance(sequencer_clock_t *clock,
                                           uint16_t bpm, uint64_t steps) {
    uint64_t numerator = steps * 30000000ull + clock->interval_remainder;
    clock->next_deadline_us += numerator / bpm;
    clock->interval_remainder = (uint32_t)(numerator % bpm);
}

static inline void sequencer_clock_start(sequencer_clock_t *clock,
                                         uint64_t now_us) {
    clock->running = true;
    clock->next_step = 0;
    clock->next_deadline_us = now_us; /* step 0 plays immediately */
    clock->interval_remainder = 0;
    clock->last_bpm = 0;
}

static inline void sequencer_clock_stop(sequencer_clock_t *clock) {
    clock->running = false;
}

/*
 * Poll the scheduler. Returns true when a step is due, with the step
 * index in *step_out. At most one step is returned per poll.
 */
static inline bool sequencer_clock_poll(sequencer_clock_t *clock,
                                        uint64_t now_us, uint16_t bpm,
                                        uint8_t *step_out) {
    if (!clock->running || now_us < clock->next_deadline_us) {
        return false;
    }

    bpm = sequencer_clock_clamp_bpm(bpm);
    if (bpm != clock->last_bpm) {
        clock->last_bpm = bpm;
        clock->interval_remainder = 0;
    }

    uint64_t lateness = now_us - clock->next_deadline_us;

    if (lateness > clock->max_lateness_us) {
        clock->max_lateness_us =
            lateness > UINT32_MAX ? UINT32_MAX : (uint32_t)lateness;
    }

    /*
     * Skip stale steps; play only the most recently due one.
     * missed = largest m with elapsed(m) <= lateness, i.e. the due
     * step is next_step + m. Start from the exact rational estimate
     * and adjust by at most one step either way.
     */
    uint64_t missed = (lateness * bpm) / 30000000ull;
    while (sequencer_clock_elapsed_us(clock, bpm, missed + 1) <= lateness) {
        missed++;
    }
    while (missed > 0 &&
           sequencer_clock_elapsed_us(clock, bpm, missed) > lateness) {
        missed--;
    }

    clock->missed_steps += (uint32_t)missed;
    *step_out = (uint8_t)((clock->next_step + missed) % NUM_STEPS);
    clock->next_step =
        (uint8_t)((clock->next_step + missed + 1u) % NUM_STEPS);
    sequencer_clock_advance(clock, bpm, missed + 1);

    return true;
}

#endif /* SEQUENCER_CLOCK_H */
