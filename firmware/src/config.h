#ifndef CONFIG_H
#define CONFIG_H

/* --- Hardware pins (RP2350 GPIO numbers) --- */

/* 8 beat/step buttons, inputs with pull-ups */
#define BUTTON_PINS {16, 17, 18, 19, 20, 21, 22, 26}
#define NUM_BUTTONS 8

/* Menu button, inputs with pull-ups */
#define MENU_BTN 27

/* Step LEDs (one per beat button) */
#define LED_GPIO_BASE 5
#define LED_COUNT     8

/* --- I2C Display (SSD1306 128x64) --- */
#define I2C_PORT         i2c0
#define I2C_SDA_PIN      0
#define I2C_SCL_PIN      1
#define SSD1306_I2C_ADDR 0x3C
#define SSD1306_WIDTH    128
#define SSD1306_HEIGHT   64

/* I2S Amplifier pins (MAX98357A)
 *   GP2 -> BCLK (Bit Clock)
 *   GP3 -> LRCLK (Left/Right Clock)
 *   GP4 -> DIN (Data In)
 *   GAIN and SD left floating for default mono operation.
 */
#define I2S_BCLK_PIN  2
#define I2S_LRCLK_PIN 3  /* LRCLK, must be BCLK + 1 on RP2 */
#define I2S_DIN_PIN   4

/* --- Audio constants --- */
#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 256
/* I2S buffer pool: 3 buffers x 256 frames @ 44.1 kHz.
 * Buffer period 5.8 ms; total queued audio up to ~17 ms.
 * Core 1 is dedicated to audio and renders in far less than one
 * period, so 3 buffers give comfortable underrun headroom without
 * adding trigger latency. Fewer would risk DMA starvation on any
 * hiccup; more would delay button/sequencer response. */
#define AUDIO_BUFFER_COUNT 3
#define I2S_DMA_CHANNEL 0
#define I2S_PIO_SM 0

/* --- Timing --- */
#define BPM_DEFAULT 120
#define DEBOUNCE_MS 50

/* --- Instruments (8 instruments) --- */
#define INST_KICK        0
#define INST_SNARE       1
#define INST_HIHAT_CLOSED 2
#define INST_HIHAT_OPEN  3
#define INST_CLAP        4
#define INST_RIM         5
#define INST_TOM_H       6
#define INST_TOM_L       7
#define NUM_INSTRUMENTS  8
#define NUM_STEPS        8

/* --- Diagnostics --- */
/* Collect audio engine statistics (counters only, no output from the
 * audio path). Set to 0 to compile instrumentation out entirely. */
#ifndef AUDIO_DIAGNOSTICS_ENABLED
#define AUDIO_DIAGNOSTICS_ENABLED 1
#endif
/* Periodic diagnostic report interval in ms from Core 0; 0 = off.
 * Off by default so USB serial output can never stall the UI loop. */
#ifndef AUDIO_DIAGNOSTICS_REPORT_MS
#define AUDIO_DIAGNOSTICS_REPORT_MS 0
#endif

/* Master gain, Q8 fixed point: 256 = unity, 0 = mute, 1024 = +12 dB.
 * Adjustable at runtime via audio_set_master_gain_q8(). */
#define MASTER_GAIN_Q8_DEFAULT 256u

/* --- Power / CPU --- */
/* Core 0 main-loop sleep between iterations (us). Button debounce is
 * 50 ms and LED flash resolution needs ~1 ms, so 500 us is invisible
 * to the user while letting Core 0 idle in WFI most of the time.
 * 0 disables (busy poll). */
#define MAIN_LOOP_SLEEP_US 500u
/* Core 1 sleep when no audio buffer is free (us). Bounds sequencer
 * poll jitter to this value while avoiding a busy spin; the buffer
 * period is 5.8 ms, so 200 us leaves ample render headroom. */
#define AUDIO_IDLE_SLEEP_US 200u

/* --- Voice pool --- */
#define MAX_VOICES 8

#endif /* CONFIG_H */
