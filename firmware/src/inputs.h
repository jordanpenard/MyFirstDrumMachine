#ifndef INPUTS_H
#define INPUTS_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

/* Call once at startup to calibrate encoder baselines. */
void inputs_init(void);

/* Poll all inputs. Returns true if any event occurred.
 * Output parameters:
 *   button_presses - bitmask of buttons just pressed (bit 0 = button 0)
 *   enc1_delta     - +1 CW, -1 CCW, 0 none
 *   enc1_push      - true on push event
 *   enc2_delta     - +1 CW, -1 CCW, 0 none
 *   enc2_push      - true on push event
 */
bool inputs_poll(uint8_t *button_presses, int8_t *enc1_delta, bool *enc1_push,
                 int8_t *enc2_delta, bool *enc2_push);

#endif /* INPUTS_H */