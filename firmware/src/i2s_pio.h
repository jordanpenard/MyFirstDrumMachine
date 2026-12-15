#ifndef I2S_PIO_H
#define I2S_PIO_H

#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"

/* I2S pins */
#define I2S_SCK_PIN 16   /* BCLK */
#define I2S_WS_PIN  17   /* LRCLK / word select */
#define I2S_SD_PIN  18   /* Serial data */

/* Audio format */
#define I2S_SAMPLE_RATE 48000
#define I2S_FRAMES 256

/* Initialise PIO-based I2S transmitter.
 * Returns PIO instance and state machine number.
 */
void i2s_pio_init(PIO *pio_out, uint *sm_out);

/* Write a stereo 16-bit block via DMA (blocking).
 * buf: pointer to int16_t samples, interleaved L,R.
 * frames: number of stereo frames (each frame = 2 samples).
 */
void i2s_pio_write_blocking(PIO pio, uint sm, const int16_t *buf, uint frames);

#endif /* I2S_PIO_H */