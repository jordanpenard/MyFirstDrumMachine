#ifndef VOICE_ALLOCATOR_H
#define VOICE_ALLOCATOR_H

/*
 * voice_allocator.h — polyphonic voice allocation policy (pure logic,
 * host-testable; the audio engine owns the actual voices).
 *
 * Policy, in order:
 *   1. An inactive voice, if any.
 *   2. Otherwise steal, preferring a voice playing the same instrument
 *      (retriggering a drum replaces its own tail, which is the least
 *      audible option and matches how drum machines usually behave).
 *   3. Among candidates, steal the voice closest to completion
 *      (fewest samples remaining).
 *   4. Voices younger than VOICE_STEAL_MIN_AGE_SAMPLES are protected
 *      while an older candidate of the same preference class exists,
 *      so a just-triggered sound's attack is not cut off by an
 *      unrelated trigger. (Retriggering the same instrument still
 *      replaces its own voice: drums are effectively monophonic.)
 *
 * Deterministic: ties resolve to the lowest voice index.
 */

#include <stdbool.h>
#include <stdint.h>

/* ~11.6 ms at 44.1 kHz: protects the attack transient. */
#define VOICE_STEAL_MIN_AGE_SAMPLES 512u

typedef struct {
    bool active;
    uint8_t instrument;
    uint32_t pos; /* samples already played */
    uint32_t len; /* total samples */
} voice_state_t;

static inline uint32_t voice_remaining(const voice_state_t *voice) {
    return voice->pos < voice->len ? voice->len - voice->pos : 0;
}

/* Returns the voice index to use, or -1 if count <= 0. */
static inline int voice_alloc_choose(const voice_state_t *voices, int count,
                                     uint8_t instrument) {
    if (count <= 0) {
        return -1;
    }

    for (int i = 0; i < count; i++) {
        if (!voices[i].active) {
            return i;
        }
    }

    /* All active: steal. Two passes — same instrument first, then any —
     * and within each pass prefer voices past the minimum age. */
    for (int same_instrument = 1; same_instrument >= 0; same_instrument--) {
        for (int protect_young = 1; protect_young >= 0; protect_young--) {
            int best = -1;
            uint32_t best_remaining = UINT32_MAX;
            for (int i = 0; i < count; i++) {
                if (same_instrument && voices[i].instrument != instrument) {
                    continue;
                }
                if (protect_young &&
                    voices[i].pos < VOICE_STEAL_MIN_AGE_SAMPLES) {
                    continue;
                }
                uint32_t remaining = voice_remaining(&voices[i]);
                if (remaining < best_remaining) {
                    best_remaining = remaining;
                    best = i;
                }
            }
            if (best >= 0) {
                return best;
            }
        }
    }

    return 0; /* unreachable when count > 0 */
}

#endif /* VOICE_ALLOCATOR_H */
