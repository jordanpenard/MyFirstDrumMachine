#include "shared.h"

/* Track patterns: bitmask per instrument, bit i = step i.
 * (Preserves the previous array initialisation exactly, including
 * hi-hat closed starting empty.) */
_Atomic uint8_t track_patterns[NUM_INSTRUMENTS] = {
    0x11,   /* kick:         steps 1 and 5 (beats 1 and 3) */
    0x44,   /* snare:        steps 3 and 7 (beats 2 and 4) */
    0x00,   /* hihat_closed: off */
    0x00,   /* hihat_open:   off */
    0x10,   /* clap:         step 5 */
    0x08,   /* rim:          step 4 */
    0x22,   /* tom_h:        steps 2 and 6 */
    0x01,   /* tom_l:        step 1 */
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
