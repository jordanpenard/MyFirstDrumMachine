/*
 * display.c — SSD1306 128x64 I2C OLED display driver.
 *
 * Dirty-state rendering: display_update() may be called as often as
 * the main loop likes; it only redraws and only sends the framebuffer
 * over I2C when something visible has actually changed.
 *
 * Why this matters: pico-ssd1306's ssd1306_show() always transfers
 * the full 1024-byte framebuffer (~23 ms at 400 kHz I2C) and the
 * library offers no partial/page update API. Previously the display
 * was fully redrawn and resent 10x per second even when static.
 * Now:
 *   - unchanged state        -> no drawing, no I2C at all
 *   - step/pattern change    -> redraw step boxes only, then show
 *   - mode/track/kit/BPM     -> full redraw, then show
 * Play mode is completely static between kit changes, so it costs
 * zero I2C traffic while playing. The old playhead is always erased
 * because the whole step-box region is cleared before redrawing it.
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


static ssd1306_t disp;

/* Last rendered state, for dirty checking. */
static struct {
    bool valid;
    uint8_t mode;
    uint8_t track;
    uint8_t step;
    uint8_t pattern;
    uint8_t collection;
    uint16_t bpm;
} last_rendered;

void display_init(void) {
    i2c_init(I2C_PORT, 400 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    sleep_ms(100);

    disp.external_vcc = false;
    ssd1306_init(&disp, SSD1306_WIDTH, SSD1306_HEIGHT, SSD1306_I2C_ADDR, I2C_PORT);
    ssd1306_clear(&disp);
    last_rendered.valid = false;
}

static void draw_step_boxes(uint8_t step, uint8_t pattern) {
    /* Clear the whole box region first so the previous playhead and
     * any deactivated step are fully erased. */
    ssd1306_clear_square(&disp, 0, 32, 64, 32);

    const int box_w = 14;
    const int box_h = 14;
    const int start_x = 0;
    const int start_y = 32;

    for (int i = 0; i < NUM_STEPS; i++) {
        int x = start_x + (i % 4) * (box_w + 2);
        int y = start_y + (i / 4) * 16;
        bool active_pat = pattern_step_is_set(pattern, (uint8_t)i);
        bool is_playhead = (i == step);

        if (active_pat) {
            ssd1306_draw_square(&disp, x, y, box_w, box_h);
            if (is_playhead) {
                ssd1306_clear_square(&disp, x + 5, y + 5, 4, 4);
            }
        } else {
            ssd1306_draw_empty_square(&disp, x, y, box_w, box_h);
            if (is_playhead) {
                ssd1306_draw_square(&disp, x + 5, y + 5, 4, 4);
            }
        }
    }
}

static void draw_sequence_screen(uint8_t track, uint8_t step,
                                 uint8_t pattern) {
    ssd1306_clear(&disp);

    char header_buf[32];
    snprintf(header_buf, sizeof(header_buf), "BPM:%d", bpm_get());
    ssd1306_draw_string(&disp, 2, 2, 1, header_buf);

    ssd1306_draw_line(&disp, 0, 12, 64, 12);

    const char *inst_name = instrument_collections[active_collection_get()]->instruments[track % NUM_INSTRUMENTS].name;
    const uint8_t *inst_icon = instrument_collections[active_collection_get()]->instruments[track % NUM_INSTRUMENTS].icon;

    ssd1306_draw_string(&disp, 2, 18, 1, inst_name);
    ssd1306_bmp_show_image_with_offset(&disp, inst_icon, 512, 64, 0);

    draw_step_boxes(step, pattern);
}

static void draw_play_screen(void) {
    ssd1306_clear(&disp);

    for (int i = 0; i < NUM_INSTRUMENTS; i++) {
        const uint8_t *inst_icon = instrument_collections[active_collection_get()]->instruments[i].icon_small;
        int x = (i % 4) * 32;
        int y = (i / 4) * 32;
        ssd1306_bmp_show_image_with_offset(&disp, inst_icon, 128, x, y);
    }
    ssd1306_clear_square(&disp, 0, 32, 128, 1);
    ssd1306_clear_square(&disp, 32, 0, 1, 64);
    ssd1306_clear_square(&disp, 64, 0, 1, 64);
    ssd1306_clear_square(&disp, 96, 0, 1, 66);
}

void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    uint8_t pattern) {
    uint8_t collection = active_collection_get();
    uint16_t current_bpm = bpm_get();

    bool full_redraw = !last_rendered.valid ||
                       mode != last_rendered.mode ||
                       collection != last_rendered.collection ||
                       (mode == MODE_SEQUENCE &&
                        (track != last_rendered.track ||
                         current_bpm != last_rendered.bpm));
    bool boxes_redraw = !full_redraw && mode == MODE_SEQUENCE &&
                        (step != last_rendered.step ||
                         pattern != last_rendered.pattern);

    if (!full_redraw && !boxes_redraw) {
        return; /* nothing visible changed: no drawing, no I2C */
    }

    if (full_redraw) {
        if (mode == MODE_SEQUENCE) {
            draw_sequence_screen(track, step, pattern);
        } else {
            draw_play_screen();
        }
    } else {
        draw_step_boxes(step, pattern);
    }

    ssd1306_show(&disp);

    last_rendered.valid = true;
    last_rendered.mode = mode;
    last_rendered.track = track;
    last_rendered.step = step;
    last_rendered.pattern = pattern;
    last_rendered.collection = collection;
    last_rendered.bpm = current_bpm;
}
