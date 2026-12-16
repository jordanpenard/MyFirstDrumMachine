#ifndef CONFIG_H
#define CONFIG_H

/* --- Hardware pins (RP2350 GPIO numbers) --- */

/* 8 beat/step buttons (GP0-GP7), inputs with pull-ups */
#define BUTTON_PINS {0, 1, 2, 3, 4, 5, 6, 7}
#define NUM_BUTTONS 8

/* Menu button, inputs with pull-ups */
#define MENU_BTN 21

/* Step LEDs (one per beat button) */
#define LED_PINS {8, 9, 10, 11, 12, 12, 14, 15}

/* --- I2C Display (SSD1306 128x64) --- */
#define I2C_PORT         i2c0
#define I2C_SDA_PIN      16
#define I2C_SCL_PIN      17
#define SSD1306_I2C_ADDR 0x3C
#define SSD1306_WIDTH    128
#define SSD1306_HEIGHT   64

/* I2S Amplifier pins (MAX98357A)
 *   GP18 -> BCLK (Bit Clock)
 *   GP19 -> LRCLK (Left/Right Clock)
 *   GP20 -> DIN (Data In)
 *   GAIN and SD left floating for default mono operation.
 */
#define I2S_BCLK_PIN  18
#define I2S_LRCLK_PIN 19  /* LRCLK, must be BCLK + 1 on RP2 */
#define I2S_DIN_PIN   20

/* --- Audio constants --- */
#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 256
#define AUDIO_BUFFER_COUNT 2   /* double buffering */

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

/* --- Voice pool --- */
#define MAX_VOICES 8

#endif /* CONFIG_H */
