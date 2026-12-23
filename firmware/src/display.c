/*
 * display.c — SSD1306 128x64 I2C OLED display driver.
 */

#include "display.h"
#include "shared.h"
#include "inputs.h"
#include "samples.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "ssd1306.h"
#include <string.h>
#include <stdio.h>


ssd1306_t disp;

void display_init(void) {
    i2c_init(I2C_PORT, 400 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    sleep_ms(100);
    
    disp.external_vcc=false;
    ssd1306_init(&disp, SSD1306_WIDTH, SSD1306_HEIGHT, SSD1306_I2C_ADDR, I2C_PORT);
    ssd1306_clear(&disp);
}

void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    volatile const uint8_t patterns[NUM_INSTRUMENTS][NUM_STEPS]) {
    ssd1306_clear(&disp);

    if (mode == MODE_SEQUENCE) {
        // Header: BPM
        char header_buf[32];
        snprintf(header_buf, sizeof(header_buf), "BPM:%d", bpm);
        ssd1306_draw_string(&disp, 2, 2, 1, header_buf);

        // Divider line
        ssd1306_draw_line(&disp, 0, 12, 64, 12);

        // Sequencer Mode Display
        const char *inst_name = instrument_collections[active_collection]->instruments[track % NUM_INSTRUMENTS].name;
        const uint8_t *inst_icon = instrument_collections[active_collection]->instruments[track % NUM_INSTRUMENTS].icon;

        // Draw instrument name and icone
        ssd1306_draw_string(&disp, 2, 18, 1, inst_name);
        ssd1306_bmp_show_image_with_offset(&disp, inst_icon, 512, 64, 0);

        // Draw 8 step boxes (2 rows of 4)
        int box_w = 14;
        int box_h = 14;
        int start_x = 0;
        int start_y = 32;

        for (int i = 0; i < NUM_STEPS; i++) {
            int x = start_x + (i%4) * (box_w + 2);
            int y = start_y + (i/4) * 16;
            bool active_pat = patterns[track][i];
            bool is_playhead = (i == step);

            if (active_pat) {
                ssd1306_draw_square(&disp, x, y, box_w, box_h);
                if (is_playhead) {
                    ssd1306_clear_square(&disp, x+5, y+5, 4, 4);
                }
            } else {
                ssd1306_draw_empty_square(&disp, x, y, box_w, box_h);
                if (is_playhead) {
                    ssd1306_draw_square(&disp, x+5, y+5, 4, 4);
                }
            }
        }
    } else if (mode == MODE_PLAY) {
        for (int i = 0; i < NUM_INSTRUMENTS; i++) {
            const uint8_t *inst_icon = instrument_collections[active_collection]->instruments[i].icon_small;
            int x = (i % 4) * 32;
            int y = (i / 4) * 32;
            ssd1306_bmp_show_image_with_offset(&disp, inst_icon, 128, x, y);
        }
        ssd1306_clear_square(&disp, 0, 32, 128, 1);
        ssd1306_clear_square(&disp, 32, 0, 1, 64);
        ssd1306_clear_square(&disp, 64, 0, 1, 64);
        ssd1306_clear_square(&disp, 96, 0, 1, 66);
    }

    ssd1306_show(&disp);
}
