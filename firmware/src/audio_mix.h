#ifndef AUDIO_MIX_H
#define AUDIO_MIX_H

/*
 * audio_mix.h — integer mixing stage helpers (pure, host-testable).
 *
 * Numerical ranges:
 *   - Voice samples are int16, per-voice gain is 0..255 applied as
 *     (sample * gain) >> 8, so one voice contributes at most ~32767.
 *   - With MAX_VOICES (8) the int32 accumulator peaks around 262k,
 *     far inside int32 range; even 16 voices at full gain (~524k)
 *     cannot overflow.
 *   - Master gain is Q8 fixed point: 256 = unity, range 0..1024
 *     (silence to +12 dB). Applied after summing, before saturation:
 *     worst case ~524k * 4 = 2.1M, still far inside int32.
 *   - Saturation to int16 happens last, exactly once.
 *   - Silence stays exact: 0 * any gain = 0.
 *
 * Future per-instrument volume / velocity fits at voice start
 * (scaling the per-voice gain), before this stage, with no change
 * needed here.
 */

#include <stdint.h>

#define MASTER_GAIN_Q8_UNITY 256u
#define MASTER_GAIN_Q8_MAX 1024u

static inline uint32_t master_gain_clamp_q8(uint32_t gain_q8) {
    return gain_q8 > MASTER_GAIN_Q8_MAX ? MASTER_GAIN_Q8_MAX : gain_q8;
}

/* Apply master gain to the summed mix (pre-saturation result). */
static inline int32_t apply_master_gain_q8(int32_t mix, uint32_t gain_q8) {
    return (int32_t)((mix * (int32_t)master_gain_clamp_q8(gain_q8)) >> 8);
}

static inline int16_t saturate_s16(int32_t value) {
    if (value > 32767) return 32767;
    if (value < -32768) return -32768;
    return (int16_t)value;
}

#endif /* AUDIO_MIX_H */
