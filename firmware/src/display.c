/*
 * display.c — Optional SPI display driver (stub for Phase 1).
 *
 * Replace with an SSD1306 or ST7789 driver once the display is chosen.
 * All functions are no-ops so the rest of the firmware compiles and runs
 * without a display wired.
 */

#include "display.h"

void display_init(void) {
    /* No-op */
}

void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    volatile const uint8_t patterns[NUM_INSTRUMENTS][NUM_STEPS]) {
    /* No-op — display not yet wired */
    (void)mode;
    (void)track;
    (void)step;
    (void)patterns;
}
