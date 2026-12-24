/*
 * audio.c — Core 1 audio rendering daemon.
 *
 * Runs on Core 1 of the RP2350. Owns:
 *   - pico_audio_i2s output (DMA-driven I2S to external DAC)
 *   - Polyphonic flash-baked PCM sample voice pool (8 instruments, 16 voices)
 *   - Sample-accurate mixing into 16-bit stereo PCM (mono output for MAX98357A)
 *   - Sequencer step clock at fixed BPM
 *
 * Reads shared state from Core 0 via shared.h globals.
 * Never touches buttons, encoders, or display.
 */

#include "audio.h"
#include "shared.h"
#include "config.h"
#include "samples.h"
#include "leds.h"
#include "sequencer_clock.h"

#include <stdio.h>
#include <stdatomic.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/audio.h"
#include "pico/audio_i2s.h"

#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"

#ifndef MAX_VOICES
#define MAX_VOICES 16
#endif

/* ------------------------------------------------------------------ */
/* Flash-baked PCM Sample Voice & Instrument Definitions              */
/* ------------------------------------------------------------------ */
typedef struct {
    const int16_t *data;
    size_t len;
    size_t pos;
    uint8_t gain;   /* 0..255 */
    uint8_t active;
    uint8_t instrument;
} SampleVoice;

static SampleVoice voices[MAX_VOICES];

/* Deadline-based step scheduler (Core 1 only) plus diagnostic mirrors
 * that Core 0 may read safely. */
static sequencer_clock_t seq_clock;
static _Atomic uint32_t seq_missed_steps;
static _Atomic uint32_t seq_max_lateness_us;

uint32_t sequencer_missed_steps(void) {
    return atomic_load_explicit(&seq_missed_steps, memory_order_relaxed);
}

uint32_t sequencer_max_lateness_us(void) {
    return atomic_load_explicit(&seq_max_lateness_us, memory_order_relaxed);
}

static void voice_init(void) {
    for (int i = 0; i < MAX_VOICES; i++) {
        voices[i].active = 0;
        voices[i].pos = 0;
        voices[i].data = NULL;
        voices[i].len = 0;
    }
}

static void voice_start(uint8_t instrument) {
    if (instrument >= NUM_INSTRUMENTS) return;
    const InstrumentSample *sample = &instrument_collections[active_collection]->instruments[instrument];
    if (!sample->data || sample->len == 0) return;

    /* Find an inactive voice slot */
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!voices[i].active) {
            voices[i].data = sample->data;
            voices[i].len = sample->len;
            voices[i].pos = 0;
            voices[i].gain = sample->default_gain;
            voices[i].active = 1;
            voices[i].instrument = instrument;
            return;
        }
    }

    /* Voice stealing: if all voices busy, steal slot 0 */
    voices[0].data = sample->data;
    voices[0].len = sample->len;
    voices[0].pos = 0;
    voices[0].gain = sample->default_gain;
    voices[0].active = 1;
    voices[0].instrument = instrument;
}

static void render_frame(int16_t *buf, uint32_t num_frames) {
    for (uint32_t i = 0; i < num_frames; i++) {
        int32_t mix = 0;

        for (int v = 0; v < MAX_VOICES; v++) {
            SampleVoice *sv = &voices[v];
            if (!sv->active) continue;

            mix += ((int32_t)sv->data[sv->pos++] * sv->gain) >> 8;

            if (sv->pos >= sv->len) {
                sv->active = 0;
            }
        }

        if (mix > 32767) mix = 32767;
        else if (mix < -32768) mix = -32768;

        buf[i] = (int16_t)mix;
    }
}

struct audio_buffer_pool *init_audio() {
    active_step = 0;

    static audio_format_t audio_format = {
        .sample_freq = SAMPLE_RATE,
        .format = AUDIO_BUFFER_FORMAT_PCM_S16,
        .channel_count = 1,
    };

    static struct audio_buffer_format producer_format = {
        .format = &audio_format,
        .sample_stride = 2,
    };

    struct audio_buffer_pool *producer_pool = audio_new_producer_pool(
        &producer_format, 3, FRAMES_PER_BUFFER);

    struct audio_i2s_config config = {
        .data_pin = I2S_DIN_PIN,
        .clock_pin_base = I2S_BCLK_PIN,
        .dma_channel = 0,
        .pio_sm = 0,
    };

    const struct audio_format *output_format = audio_i2s_setup(&audio_format, &config);
    if (!output_format) {
        panic("PicoAudio: Unable to open audio device.\n");
    }

    if (!audio_i2s_connect(producer_pool)) {
        panic("PicoAudio: Unable to connect audio device.\n");
    }

    audio_i2s_set_enabled(true);

    voice_init();

    return producer_pool;
}

void process_audio(struct audio_buffer_pool *producer_pool) {
    audio_buffer_t *buf = take_audio_buffer(producer_pool, false);
    if (!buf) return;

    int16_t *samples = (int16_t *)buf->buffer->bytes;
    render_frame(samples, FRAMES_PER_BUFFER);
    buf->sample_count = FRAMES_PER_BUFFER;
    
    give_audio_buffer(producer_pool, buf);

    /* Sequencer: deadline-based scheduling (see sequencer_clock.h).
     * Starting plays step 0 immediately; delayed polls skip stale steps
     * instead of bursting, and jitter never accumulates into drift. */
    uint64_t now_us = time_us_64();
    if (sequencer_running && !seq_clock.running) {
        sequencer_clock_start(&seq_clock, now_us);
    } else if (!sequencer_running && seq_clock.running) {
        sequencer_clock_stop(&seq_clock);
    }

    uint8_t step;
    if (sequencer_clock_poll(&seq_clock, now_us, bpm, &step)) {
        active_step = step;

        for (int inst = 0; inst < NUM_INSTRUMENTS; inst++) {
            if (pattern_step_is_set(track_pattern_get((uint8_t)inst), step)) {
                voice_start((uint8_t)inst);
            }
        }

        led_flash(step, 100);

        atomic_store_explicit(&seq_missed_steps, seq_clock.missed_steps,
                              memory_order_relaxed);
        atomic_store_explicit(&seq_max_lateness_us,
                              seq_clock.max_lateness_us,
                              memory_order_relaxed);
    }

    int8_t trig;
    while (audio_pop_trigger(&trig)) {
        if (trig >= 0) {
            voice_start((uint8_t)trig);
        }
    }
}

#ifdef AUDIO_ON_CORE1
void audio_core1_entry(void) {

    struct audio_buffer_pool *producer_pool = init_audio();

    while (true) {
        process_audio(producer_pool);
    }
}
#endif
