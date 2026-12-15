#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include "config.h"

/* Core 1 audio rendering daemon entry point.
 * Runs on Core 1. Initialises I2S, voice pool, step clock, and render loop.
 * Never returns.
 */
void audio_core1_entry(void);

/* Trigger a single instrument voice immediately (play mode fire-and-forget).
 * Called from Core 0. Safe to call from either core.
 */
void audio_trigger_voice(uint8_t instrument);

#endif /* AUDIO_H */