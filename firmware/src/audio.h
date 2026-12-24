#ifndef AUDIO_H
#define AUDIO_H

#include <stddef.h>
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

/* Master gain (Q8: 256 = unity). Safe to set from Core 0;
 * takes effect from the next audio buffer. */
void audio_set_master_gain_q8(uint32_t gain_q8);
uint32_t audio_get_master_gain_q8(void);

/* Voice allocation diagnostics (safe to read from Core 0). */
uint32_t audio_voice_steals(void);
uint32_t audio_max_simultaneous_voices(void);

#endif /* AUDIO_H */
/*
 * Audio engine diagnostics snapshot. All fields are plain counters
 * collected on Core 1 and read from Core 0; each is individually
 * atomic, so a snapshot may mix values from adjacent buffers, which
 * is fine for diagnostics.
 *
 * buffer_acquire_misses counts polls where no free buffer was
 * available. With a polling loop that is normal back-pressure (all
 * buffers queued for DMA), NOT an underrun. A real underrun risk
 * shows up as render time approaching the buffer period
 * (FRAMES_PER_BUFFER / SAMPLE_RATE) or max_render_us spikes.
 * give_audio_buffer() has no failure return in pico-extras, so
 * submission failures cannot be counted; buffers_rendered is the
 * submission count.
 */
typedef struct {
    uint32_t buffers_rendered;
    uint32_t buffer_acquire_misses;
    uint32_t max_render_us;
    uint32_t avg_render_us;
    uint32_t peak_mix_abs; /* pre-saturation; >32767 means clipping */
    uint32_t max_simultaneous_voices;
    uint32_t voice_steals;
    uint32_t trigger_queue_dropped;
    uint32_t trigger_queue_high_water;
    uint32_t sequencer_missed_steps;
    uint32_t sequencer_max_lateness_us;
    uint32_t led_flash_dropped;
} audio_diagnostics_t;

void audio_diagnostics_snapshot(audio_diagnostics_t *out);
/* Format a one-line report. Returns chars written (excluding NUL). */
int audio_diagnostics_report(char *buf, size_t buf_size);
