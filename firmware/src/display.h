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
 * pattern:   step bitmask of the selected track (bit i = step i)
 */
void display_update(uint8_t mode, uint8_t track, uint8_t step,
                    uint8_t pattern);

#endif /* DISPLAY_H */
