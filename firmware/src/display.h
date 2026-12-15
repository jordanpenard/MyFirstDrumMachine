#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include "config.h"

/* Initialise the SSD1306 I2C display */
void display_init(void);

/* Refresh the display with current sequencer state
 * mode:      MODE_PLAY or MODE_SEQUENCE
 * track:     currently selected instrument index (0-7)
 * step:      active step / playhead (0-NUM_STEPS-1)
 * patterns:  track_patterns array from shared.h
 */
void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    volatile const uint8_t patterns[NUM_INSTRUMENTS][NUM_STEPS]);

#endif /* DISPLAY_H */
