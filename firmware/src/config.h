#ifndef CONFIG_H
#define CONFIG_H

/* --- Hardware pins (RP2350 GPIO numbers) --- */

/* 8 beat/step buttons (GP0-GP7), inputs with pull-ups */
#define BUTTON_PINS {0, 1, 2, 3, 4, 5, 6, 7}
#define NUM_BUTTONS 8

/* Menu button */
#define MENU_BTN 8

/* Rotary encoder 1: CLK, DT, push button */
#define ENC1_CLK 8
#define ENC1_DT  9
#define ENC1_BTN 12

/* Rotary encoder 2: CLK, DT, push button */
#define ENC2_CLK 10
#define ENC2_DT  11
#define ENC2_BTN 13

/* Step LEDs (one per beat button, optional) */
#define LED_PINS {20, 21, 22, 23, 24, 25, 26, 27}

/* I2S DAC pins */
#define I2S_SCK_PIN 16
#define I2S_WS_PIN  17   /* must be SCK + 1 on RP2 */
#define I2S_SD_PIN  18

/* --- Audio constants --- */
#define SAMPLE_RATE 48000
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
/* --- I2C Display (SSD1306 128x64) --- */
#define I2C_PORT         i2c1
#define I2C_SDA_PIN      14
#define I2C_SCL_PIN      15
#define SSD1306_I2C_ADDR 0x3C
