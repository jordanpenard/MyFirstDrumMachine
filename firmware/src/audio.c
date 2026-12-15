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

#include "pico/stdlib.h"
#include "pico/audio.h"
#include "pico/audio_i2s.h"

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

typedef struct {
    const int16_t *data;
    size_t len;
    uint8_t default_gain;
} InstrumentDef;

static const InstrumentDef instruments[NUM_INSTRUMENTS] = {
    [INST_KICK]        = { kick_data,         kick_len,         220 },
    [INST_SNARE]       = { snare_data,        snare_len,        200 },
    [INST_HIHAT_CLOSED]= { hihat_closed_data, hihat_closed_len, 160 },
    [INST_HIHAT_OPEN]  = { hihat_open_1_data, hihat_open_1_len, 170 },
    [INST_CLAP]        = { clap_1_data,       clap_1_len,       180 },
    [INST_RIM]         = { rim_data,          rim_len,          150 },
    [INST_TOM_H]       = { tom_h_data,        tom_h_len,        190 },
    [INST_TOM_L]       = { tom_l_data,        tom_l_len,        210 },
};

static SampleVoice voices[MAX_VOICES];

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
    const InstrumentDef *def = &instruments[instrument];
    if (!def->data || def->len == 0) return;

    /* Find an inactive voice slot */
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!voices[i].active) {
            voices[i].data = def->data;
            voices[i].len = def->len;
            voices[i].pos = 0;
            voices[i].gain = def->default_gain;
            voices[i].active = 1;
            voices[i].instrument = instrument;
            return;
        }
    }

    /* Voice stealing: if all voices busy, steal slot 0 */
    voices[0].data = def->data;
    voices[0].len = def->len;
    voices[0].pos = 0;
    voices[0].gain = def->default_gain;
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

        int16_t sample_out = (int16_t)mix;
        /* Duplicate mono sample into both left and right I2S DMA slots for MAX98357A */
        buf[i * 2]     = sample_out;
        buf[i * 2 + 1] = sample_out;
    }
}

void audio_core1_entry(void) {
    audio_format_t format = {
        .sample_freq = SAMPLE_RATE,
        .format = AUDIO_BUFFER_FORMAT_PCM_S16,
        .channel_count = 2,
    };

    audio_buffer_format_t buffer_format = {
        .format = &format,
        .sample_stride = sizeof(int16_t),
    };

    audio_buffer_pool_t *producer_pool = audio_new_producer_pool(
        &buffer_format, 3, FRAMES_PER_BUFFER);

    audio_i2s_config_t i2s_config = {
        .data_pin = I2S_SD_PIN,
        .clock_pin_base = I2S_SCK_PIN,
        .dma_channel = 0,
        .pio_sm = 0,
    };

    const audio_format_t *actual_format = audio_i2s_setup(&format, &i2s_config);
    if (!actual_format) {
        while (1) tight_loop_contents();
    }

    if (!audio_i2s_connect(producer_pool)) {
        while (1) tight_loop_contents();
    }

    voice_init();

    active_step = 0;
    sequencer_running = true;
    note_trigger = -1;

    uint32_t step_interval_us = (60000000u / bpm) / 2;
    absolute_time_t last_step_time = get_absolute_time();

    while (true) {
        audio_buffer_t *buf = take_audio_buffer(producer_pool, true);
        if (!buf) continue;

        int16_t *samples = (int16_t *)buf->buffer->bytes;
        render_frame(samples, FRAMES_PER_BUFFER);
        buf->sample_count = FRAMES_PER_BUFFER;
        give_audio_buffer(producer_pool, buf);

        absolute_time_t now = get_absolute_time();
        if (sequencer_running &&
            absolute_time_diff_us(last_step_time, now) >= step_interval_us) {
            last_step_time = now;
            active_step = (active_step + 1) % NUM_STEPS;

            for (int inst = 0; inst < NUM_INSTRUMENTS; inst++) {
                if (track_patterns[inst][active_step]) {
                    voice_start((uint8_t)inst);
                }
            }
        }

        int8_t trig = note_trigger;
        if (trig >= 0) {
            note_trigger = -1;
            voice_start((uint8_t)trig);
        }
    }
}

void audio_trigger_voice(uint8_t instrument) {
    note_trigger = (int8_t)instrument;
}
