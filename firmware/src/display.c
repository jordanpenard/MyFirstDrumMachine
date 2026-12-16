/*
 * display.c — SSD1306 128x64 I2C OLED display driver.
 */

#include "display.h"
#include "font.h"
#include "shared.h"
#include "inputs.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <string.h>
#include <stdio.h>

#define SSD1306_WIDTH  128
#define SSD1306_HEIGHT 64

static uint8_t fb[128 * 64 / 8];

static void ssd1306_send_cmd(uint8_t cmd) {
    uint8_t buf[2] = {0x00, cmd};
    i2c_write_blocking(I2C_PORT, SSD1306_I2C_ADDR, buf, 2, false);
}

static void ssd1306_send_data(const uint8_t *data, size_t len) {
    static uint8_t buf[128 * 64 / 8 + 1];
    buf[0] = 0x40;
    memcpy(&buf[1], data, len);
    i2c_write_blocking(I2C_PORT, SSD1306_I2C_ADDR, buf, len + 1, false);
}

void display_init(void) {
    i2c_init(I2C_PORT, 400 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    sleep_ms(100);

    uint8_t cmds[] = {
        0xAE, // Display off
        0xD5, 0x80, // Set display clock divide ratio/oscillator frequency
        0xA8, 0x3F, // Set multiplex ratio (1 to 64)
        0xD3, 0x00, // Set display offset
        0x40,       // Set start line
        0x8D, 0x14, // Charge pump
        0x20, 0x00, // Memory mode (horizontal)
        0xA1,       // Segment remap
        0xC8,       // COM output scan direction
        0xDA, 0x12, // COM pins hardware configuration
        0x81, 0xCF, // Set contrast control
        0xD9, 0xF1, // Set pre-charge period
        0xDB, 0x40, // Set VCOMH deselect level
        0xA4,       // Entire display on (resume)
        0xA6,       // Normal display (non-inverted)
        0xAF        // Display on
    };

    for (size_t i = 0; i < sizeof(cmds); i++) {
        ssd1306_send_cmd(cmds[i]);
    }

    memset(fb, 0, sizeof(fb));
    ssd1306_send_data(fb, sizeof(fb));
}

static void draw_pixel(int x, int y, bool on) {
    if (x < 0 || x >= SSD1306_WIDTH || y < 0 || y >= SSD1306_HEIGHT) return;
    if (on) {
        fb[x + (y / 8) * SSD1306_WIDTH] |= (1 << (y % 8));
    } else {
        fb[x + (y / 8) * SSD1306_WIDTH] &= ~(1 << (y % 8));
    }
}



static void draw_char(int x, int y, char c, bool on) {
    int idx = (unsigned char)c - 32;
    if (idx < 0 || idx >= 96) {
        idx = 0; // default to space for unsupported chars
    }
    for (int col = 0; col < 5; col++) {
        uint8_t line = font5x7[idx][col];
        for (int row = 0; row < 7; row++) {
            if (line & (1 << row)) {
                draw_pixel(x + col, y + row, on);
            }
        }
    }
}


static void draw_string(int x, int y, const char *str, bool on) {
    while (*str) {
        draw_char(x, y, *str, on);
        x += 6;
        str++;
    }
}

static void draw_rect(int x, int y, int w, int h, bool on) {
    for (int px = x; px < x + w; px++) {
        draw_pixel(px, y, on);
        draw_pixel(px, y + h - 1, on);
    }
    for (int py = y; py < y + h; py++) {
        draw_pixel(x, py, on);
        draw_pixel(x + w - 1, py, on);
    }
}

static void fill_rect(int x, int y, int w, int h, bool on) {
    for (int px = x; px < x + w; px++) {
        for (int py = y; py < y + h; py++) {
            draw_pixel(px, py, on);
        }
    }
}

static const char *inst_names[NUM_INSTRUMENTS] = {
    "KICK", "SNARE", "HH CL", "HH OP", "CLAP", "RIM", "TOM H", "TOM L"
};

void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    volatile const uint8_t patterns[NUM_INSTRUMENTS][NUM_STEPS]) {
    memset(fb, 0, sizeof(fb));

    // Header: Mode and BPM
    char header_buf[32];
    snprintf(header_buf, sizeof(header_buf), "%s | BPM:%d", (mode == MODE_PLAY) ? "PLAY" : "SEQ", bpm);
    draw_string(2, 2, header_buf, true);

    // Divider line
    for (int x = 0; x < 128; x++) {
        draw_pixel(x, 12, true);
    }

    if (mode == MODE_SEQUENCE) {
        // Sequencer Mode Display
        char track_buf[32];
        snprintf(track_buf, sizeof(track_buf), "TRK: %s", inst_names[track % NUM_INSTRUMENTS]);
        draw_string(2, 18, track_buf, true);

        // Draw 8 step boxes
        int box_w = 14;
        int box_h = 24;
        int start_x = 2;
        int start_y = 34;

        for (int i = 0; i < NUM_STEPS; i++) {
            int x = start_x + i * (box_w + 2);
            bool active_pat = patterns[track][i];
            bool is_playhead = (i == step);

            if (is_playhead) {
                fill_rect(x, start_y, box_w, box_h, true);
                // Draw inner box inverted or blank for text
                draw_rect(x, start_y, box_w, box_h, false);
            } else if (active_pat) {
                fill_rect(x, start_y, box_w, box_h, true);
            } else {
                draw_rect(x, start_y, box_w, box_h, true);
            }

            // Step number
            char num_buf[2];
            snprintf(num_buf, sizeof(num_buf), "%d", i + 1);
            // Draw small indicator inside box
            if (!active_pat && !is_playhead) {
                draw_string(x + 4, start_y + 8, num_buf, true);
            }
        }
    } else {
        // Play Mode Display
        draw_string(2, 20, "READY TO PLAY", true);
        draw_string(2, 35, "PRESS BUTTONS 1-8", true);
        
        // Show instrument pads grid status
        for (int i = 0; i < NUM_INSTRUMENTS; i++) {
            int x = 4 + (i % 4) * 30;
            int y = 48 + (i / 4) * 12;
            draw_rect(x, y, 28, 10, true);
        }
    }

    ssd1306_send_data(fb, sizeof(fb));
}
