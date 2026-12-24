#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include "config.h"

#ifdef AUDIO_ON_CORE1
/* Core 1 audio rendering daemon entry point.
 * Runs on Core 1. Initialises I2S, voice pool, step clock, and render loop.
 * Never returns.
 */
void audio_core1_entry(void);
#endif

struct audio_buffer_pool *init_audio();

void process_audio(struct audio_buffer_pool *producer_pool);

/* Sequencer timing diagnostics (safe to read from Core 0). */
uint32_t sequencer_missed_steps(void);
uint32_t sequencer_max_lateness_us(void);

/* Voice allocation diagnostics (safe to read from Core 0). */
uint32_t audio_voice_steals(void);
uint32_t audio_max_simultaneous_voices(void);

#endif /* AUDIO_H */