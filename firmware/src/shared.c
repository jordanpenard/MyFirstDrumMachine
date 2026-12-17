#include "shared.h"

/* Track patterns: each instrument has 8 steps (on/off) */
volatile uint8_t track_patterns[NUM_INSTRUMENTS][NUM_STEPS] = {
    {1, 0, 0, 0, 1, 0, 0, 0},   /* kick:         beats 1 and 3 */
    {0, 0, 1, 0, 0, 0, 1, 0},   /* snare:        beats 2 and 4 */
    {0, 0, 0, 0, 0, 0, 0, 0},   /* hihat_closed: every step    */
    {0, 0, 0, 0, 0, 0, 0, 0},   /* hihat_open:   off           */
    {0, 0, 0, 0, 1, 0, 0, 0},   /* clap:         step 5        */
    {0, 0, 0, 1, 0, 0, 0, 0},   /* rim:          step 4        */
    {0, 1, 0, 0, 0, 1, 0, 0},   /* tom_h:        steps 2 and 6 */
    {1, 0, 0, 0, 0, 0, 0, 0},   /* tom_l:        step 1        */
};

/* Single-producer / single-consumer event queue */
volatile int8_t note_event_queue[EVENT_QUEUE_SIZE];
volatile uint8_t note_event_head = 0;
volatile uint8_t note_event_tail = 0;

/* BPM */
volatile uint16_t bpm = BPM_DEFAULT;

/* Active step position */
volatile uint8_t active_step = 0;

/* Active instrument collection */
volatile uint8_t active_collection = 0;

/* Whether the sequencer is running */
volatile bool sequencer_running = false;

void audio_trigger_voice(uint8_t instrument) {
    uint8_t next_head = (note_event_head + 1) % EVENT_QUEUE_SIZE;
    if (next_head != note_event_tail) {
        note_event_queue[note_event_head] = (int8_t)instrument;
        note_event_head = next_head;
    }
}

bool audio_pop_trigger(int8_t *instrument) {
    if (note_event_tail == note_event_head) {
        return false;
    }
    *instrument = note_event_queue[note_event_tail];
    note_event_tail = (note_event_tail + 1) % EVENT_QUEUE_SIZE;
    return true;
}
