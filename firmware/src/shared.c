#include "shared.h"

/* Track patterns: each instrument has 8 steps (on/off) */
volatile uint8_t track_patterns[NUM_INSTRUMENTS][NUM_STEPS] = {
    {1, 0, 0, 0, 1, 0, 0, 0},   /* kick:         beats 1 and 3 */
    {0, 0, 1, 0, 0, 0, 1, 0},   /* snare:        beats 2 and 4 */
    {1, 1, 1, 1, 1, 1, 1, 1},   /* hihat_closed: every step    */
    {0, 0, 0, 0, 0, 0, 0, 0},   /* hihat_open:   off           */
    {0, 0, 0, 0, 1, 0, 0, 0},   /* clap:         step 5        */
    {0, 0, 0, 1, 0, 0, 0, 0},   /* rim:          step 4        */
    {0, 1, 0, 0, 0, 1, 0, 0},   /* tom_h:        steps 2 and 6 */
    {1, 0, 0, 0, 0, 0, 0, 0},   /* tom_l:        step 1        */
};

/* Fire-and-forget note trigger for play mode */
volatile int8_t note_trigger = -1;

/* BPM */
volatile uint16_t bpm = BPM_DEFAULT;

/* Active step position */
volatile uint8_t active_step = 0;

/* Whether the sequencer is running */
volatile bool sequencer_running = false;