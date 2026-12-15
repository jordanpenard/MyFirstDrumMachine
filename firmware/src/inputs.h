#ifndef INPUTS_H
#define INPUTS_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

/* Call once at startup to initialise inputs. */
void inputs_init(void);

/* Poll all inputs. Returns true if any event occurred.
 * Output parameters:
 *   button_presses - bitmask of beat buttons just pressed (bit 0 = button 0)
 *   menu_short     - true if menu button was short-pressed
 *   menu_long      - true if menu button was long-pressed (>600ms)
 */
bool inputs_poll(uint8_t *button_presses, bool *menu_short, bool *menu_long);

#endif /* INPUTS_H */
