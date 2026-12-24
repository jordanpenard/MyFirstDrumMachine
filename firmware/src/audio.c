/*
 * audio.c — Core 1 audio rendering daemon.
 *
 * Runs on Core 1 of the RP2350. Owns:
 *   - pico_audio_i2s output (DMA-driven I2S to external DAC)
 *   - Polyphonic flash-baked PCM sample voice pool (8 instruments, MAX_VOICES voices, 8 by default in config.h)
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
#include "voice_allocator.h"
#include "audio_mix.h"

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
/* Samples of fade-out applied to a stolen voice's tail (~0.7 ms),
 * enough to avoid a click without audible overlap. */
#define VOICE_STEAL_FADE_SAMPLES 32u

typedef struct {
    const int16_t *data;
    size_t len;
    size_t pos;
    uint8_t gain;   /* 0..255 */
    uint8_t active;
    uint8_t instrument;
    /* Fading tail of the previous sound after a steal. */
    const int16_t *fade_data;
    size_t fade_len;
    size_t fade_pos;
    uint8_t fade_gain;
    uint8_t fade_remaining;
} SampleVoice;

#if AUDIO_DIAGNOSTICS_ENABLED
static _Atomic uint32_t diag_buffers_rendered;
static _Atomic uint32_t diag_buffer_acquire_misses;
static _Atomic uint32_t diag_max_render_us;
static _Atomic uint32_t diag_total_render_us; /* wraps; avg is approximate */
static _Atomic uint32_t diag_peak_mix_abs;
#define DIAG_INC(counter) \
    atomic_fetch_add_explicit(&(counter), 1u, memory_order_relaxed)
#define DIAG_MAX(counter, value) do { \
    if ((value) > atomic_load_explicit(&(counter), memory_order_relaxed)) \
        atomic_store_explicit(&(counter), (value), memory_order_relaxed); \
} while (0)
#else
#define DIAG_INC(counter) ((void)0)
#define DIAG_MAX(counter, value) ((void)0)
#endif

static _Atomic uint32_t master_gain_q8 = MASTER_GAIN_Q8_DEFAULT;

void audio_set_master_gain_q8(uint32_t gain_q8) {
    atomic_store_explicit(&master_gain_q8, master_gain_clamp_q8(gain_q8),
                          memory_order_relaxed);
}

uint32_t audio_get_master_gain_q8(void) {
    return atomic_load_explicit(&master_gain_q8, memory_order_relaxed);
}

static _Atomic uint32_t voice_steal_count;
static _Atomic uint32_t voice_max_simultaneous;

uint32_t audio_voice_steals(void) {
    return atomic_load_explicit(&voice_steal_count, memory_order_relaxed);
}

uint32_t audio_max_simultaneous_voices(void) {
    return atomic_load_explicit(&voice_max_simultaneous,
                                memory_order_relaxed);
}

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
        voices[i].fade_remaining = 0;
        voices[i].pos = 0;
        voices[i].data = NULL;
        voices[i].len = 0;
    }
}

static void voice_start(uint8_t instrument) {
    if (instrument >= NUM_INSTRUMENTS) return;
    const InstrumentSample *sample = &instrument_collections[active_collection_get()]->instruments[instrument];
    if (!sample->data || sample->len == 0) return;

    voice_state_t snapshot[MAX_VOICES];
    for (int i = 0; i < MAX_VOICES; i++) {
        snapshot[i] = (voice_state_t){
            .active = voices[i].active != 0,
            .instrument = voices[i].instrument,
            .pos = (uint32_t)voices[i].pos,
            .len = (uint32_t)voices[i].len,
        };
    }

    int index = voice_alloc_choose(snapshot, MAX_VOICES, instrument);
    if (index < 0) return;
    SampleVoice *voice = &voices[index];

    if (voice->active) {
        /* Steal: keep the old tail fading out under the new sound. */
        voice->fade_data = voice->data;
        voice->fade_len = voice->len;
        voice->fade_pos = voice->pos;
        voice->fade_gain = voice->gain;
        voice->fade_remaining = VOICE_STEAL_FADE_SAMPLES;
        atomic_fetch_add_explicit(&voice_steal_count, 1u,
                                  memory_order_relaxed);
    }

    voice->data = sample->data;
    voice->len = sample->len;
    voice->pos = 0;
    voice->gain = sample->default_gain;
    voice->active = 1;
    voice->instrument = instrument;

    uint32_t active_count = 0;
    for (int i = 0; i < MAX_VOICES; i++) {
        if (voices[i].active) active_count++;
    }
    if (active_count > atomic_load_explicit(&voice_max_simultaneous,
                                            memory_order_relaxed)) {
        atomic_store_explicit(&voice_max_simultaneous, active_count,
                              memory_order_relaxed);
    }
}

static uint32_t render_frame(int16_t *buf, uint32_t num_frames,
                             uint32_t gain_q8) {
    uint32_t peak = 0;
    for (uint32_t i = 0; i < num_frames; i++) {
        int32_t mix = 0;

        for (int v = 0; v < MAX_VOICES; v++) {
            SampleVoice *sv = &voices[v];
            if (!sv->active) continue;

            mix += ((int32_t)sv->data[sv->pos++] * sv->gain) >> 8;

            if (sv->fade_remaining > 0 && sv->fade_pos < sv->fade_len) {
                int32_t tail =
                    ((int32_t)sv->fade_data[sv->fade_pos++] * sv->fade_gain) >> 8;
                mix += (tail * sv->fade_remaining) >> 5; /* /32 ramp */
                sv->fade_remaining--;
            }

            if (sv->pos >= sv->len) {
                sv->active = 0;
            }
        }

        /* Master gain after summing; peak is post-gain,
         * pre-saturation, so >32767 in diagnostics means clipping. */
        mix = apply_master_gain_q8(mix, gain_q8);

        uint32_t abs_mix = mix < 0 ? (uint32_t)-mix : (uint32_t)mix;
        if (abs_mix > peak) peak = abs_mix;

        buf[i] = saturate_s16(mix);
    }
    return peak;
}

struct audio_buffer_pool *init_audio() {
    active_step_set(0);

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
        &producer_format, AUDIO_BUFFER_COUNT, FRAMES_PER_BUFFER);
    if (!producer_pool) {
        panic("PicoAudio: Unable to create producer pool.\n");
    }

    struct audio_i2s_config config = {
        .data_pin = I2S_DIN_PIN,
        .clock_pin_base = I2S_BCLK_PIN,
        .dma_channel = I2S_DMA_CHANNEL,
        .pio_sm = I2S_PIO_SM,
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

/*
 * Poll sequencer and note triggers. Runs before buffer handling so
 * steps/triggers are serviced on time even when every audio buffer
 * is queued for DMA, and voices started here are included in the
 * buffer rendered immediately afterwards. Voice positions only
 * advance during rendering, so triggering while buffers are queued
 * never loses the start of a sample.
 */
static void poll_sequencer_and_triggers(void) {
    uint64_t now_us = time_us_64();
    if (sequencer_running_get() && !seq_clock.running) {
        sequencer_clock_start(&seq_clock, now_us);
    } else if (!sequencer_running_get() && seq_clock.running) {
        sequencer_clock_stop(&seq_clock);
    }

    uint8_t step;
    if (sequencer_clock_poll(&seq_clock, now_us, bpm_get(), &step)) {
        active_step_set(step);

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

/*
 * Buffer lifecycle (pico-extras pico_audio_i2s): take a free buffer
 * from the producer pool (non-blocking; NULL means all buffers are
 * queued for DMA, which is normal back-pressure), render into it,
 * set sample_count, and give it back, which queues it for the PIO/DMA
 * I2S output. Ownership passes to the DMA side on give; the buffer
 * returns to the free list when playback of it completes. We never
 * touch a buffer after giving it, and never block waiting for one,
 * so the sequencer poll above always runs.
 */
void process_audio(struct audio_buffer_pool *producer_pool) {
    poll_sequencer_and_triggers();

    audio_buffer_t *buf = take_audio_buffer(producer_pool, false);
    if (!buf) {
        DIAG_INC(diag_buffer_acquire_misses);
#if AUDIO_IDLE_SLEEP_US > 0
        /* All buffers queued for DMA: idle briefly instead of
         * busy-spinning. Sequencer was already polled above, and
         * the next poll is at most AUDIO_IDLE_SLEEP_US late. */
        sleep_us(AUDIO_IDLE_SLEEP_US);
#endif
        return;
    }

    /* Defensive: never write past the buffer the pool gave us. */
    uint32_t frames = FRAMES_PER_BUFFER;
    if (frames > buf->max_sample_count) {
        frames = buf->max_sample_count;
    }

    int16_t *samples = (int16_t *)buf->buffer->bytes;
#if AUDIO_DIAGNOSTICS_ENABLED
    uint64_t render_start_us = time_us_64();
#endif
    uint32_t peak = render_frame(samples, frames,
                                 audio_get_master_gain_q8());
#if AUDIO_DIAGNOSTICS_ENABLED
    uint32_t render_us = (uint32_t)(time_us_64() - render_start_us);
    DIAG_INC(diag_buffers_rendered);
    DIAG_MAX(diag_max_render_us, render_us);
    atomic_fetch_add_explicit(&diag_total_render_us, render_us,
                              memory_order_relaxed);
    DIAG_MAX(diag_peak_mix_abs, peak);
#else
    (void)peak;
#endif
    buf->sample_count = frames;

    give_audio_buffer(producer_pool, buf);
}

#ifdef AUDIO_ON_CORE1
void audio_core1_entry(void) {

    struct audio_buffer_pool *producer_pool = init_audio();

    while (true) {
        process_audio(producer_pool);
    }
}
#endif

void audio_diagnostics_snapshot(audio_diagnostics_t *out) {
#if AUDIO_DIAGNOSTICS_ENABLED
    out->buffers_rendered =
        atomic_load_explicit(&diag_buffers_rendered, memory_order_relaxed);
    out->buffer_acquire_misses = atomic_load_explicit(
        &diag_buffer_acquire_misses, memory_order_relaxed);
    out->max_render_us =
        atomic_load_explicit(&diag_max_render_us, memory_order_relaxed);
    uint32_t total_render_us =
        atomic_load_explicit(&diag_total_render_us, memory_order_relaxed);
    out->avg_render_us = out->buffers_rendered
        ? total_render_us / out->buffers_rendered : 0;
    out->peak_mix_abs =
        atomic_load_explicit(&diag_peak_mix_abs, memory_order_relaxed);
#else
    out->buffers_rendered = 0;
    out->buffer_acquire_misses = 0;
    out->max_render_us = 0;
    out->avg_render_us = 0;
    out->peak_mix_abs = 0;
#endif
    out->max_simultaneous_voices = audio_max_simultaneous_voices();
    out->voice_steals = audio_voice_steals();
    out->trigger_queue_dropped = audio_trigger_dropped_count();
    out->trigger_queue_high_water = audio_trigger_queue_high_water();
    out->sequencer_missed_steps = sequencer_missed_steps();
    out->sequencer_max_lateness_us = sequencer_max_lateness_us();
    out->led_flash_dropped = led_flash_dropped_count();
}

int audio_diagnostics_report(char *buf, size_t buf_size) {
    audio_diagnostics_t d;
    audio_diagnostics_snapshot(&d);
    uint32_t buffer_period_us =
        (uint32_t)((uint64_t)FRAMES_PER_BUFFER * 1000000u / SAMPLE_RATE);
    return snprintf(buf, buf_size,
        "audio: buffers=%lu acquire_miss=%lu render avg=%luus max=%luus "
        "(period %luus) peak=%lu voices max=%lu steals=%lu "
        "trig dropped=%lu hw=%lu seq missed=%lu late_max=%luus led_dropped=%lu",
        (unsigned long)d.buffers_rendered,
        (unsigned long)d.buffer_acquire_misses,
        (unsigned long)d.avg_render_us,
        (unsigned long)d.max_render_us,
        (unsigned long)buffer_period_us,
        (unsigned long)d.peak_mix_abs,
        (unsigned long)d.max_simultaneous_voices,
        (unsigned long)d.voice_steals,
        (unsigned long)d.trigger_queue_dropped,
        (unsigned long)d.trigger_queue_high_water,
        (unsigned long)d.sequencer_missed_steps,
        (unsigned long)d.sequencer_max_lateness_us,
        (unsigned long)d.led_flash_dropped);
}
