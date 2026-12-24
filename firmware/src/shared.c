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

/*
 * Note trigger queue — lock-free SPSC ring buffer.
 *
 * Synchronisation (same pattern as the LED flash queues in leds.c):
 * the producer writes the slot, then release-stores head; the consumer
 * acquire-loads head before reading the slot, so event contents are
 * fully visible. The consumer release-stores tail after reading; the
 * producer acquire-loads tail before reusing a slot. head/tail are
 * monotonic counters, so full (head - tail == size, all 32 slots
 * usable) and empty (head == tail) are unambiguous and counter
 * wraparound is harmless. On the RP2350's Cortex-M33 cores these
 * acquire/release operations compile to lda/stl instructions; no
 * mutex, no blocking, no allocation in the audio path.
 *
 * Statically zero-initialised and first used after Core 0 init, so
 * there is no startup race; there is no shutdown path (Core 1 runs
 * for the life of the program).
 */
_Static_assert((EVENT_QUEUE_SIZE & (EVENT_QUEUE_SIZE - 1u)) == 0,
               "EVENT_QUEUE_SIZE must be a power of two");

static int8_t note_event_queue[EVENT_QUEUE_SIZE];
static _Atomic uint32_t note_event_head; /* producer-owned */
static _Atomic uint32_t note_event_tail; /* consumer-owned */
static _Atomic uint32_t note_event_dropped;
static _Atomic uint32_t note_event_high_water;

/* BPM */
volatile uint16_t bpm = BPM_DEFAULT;

/* Active step position */
volatile uint8_t active_step = 0;

/* Active instrument collection */
volatile uint8_t active_collection = 0;

/* Whether the sequencer is running */
volatile bool sequencer_running = false;

void audio_trigger_voice(uint8_t instrument) {
    uint32_t head = atomic_load_explicit(&note_event_head,
                                         memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&note_event_tail,
                                         memory_order_acquire);

    if (head - tail >= EVENT_QUEUE_SIZE) {
        atomic_fetch_add_explicit(&note_event_dropped, 1u,
                                  memory_order_relaxed);
        return;
    }

    note_event_queue[head & (EVENT_QUEUE_SIZE - 1u)] = (int8_t)instrument;
    atomic_store_explicit(&note_event_head, head + 1u,
                          memory_order_release);

    uint32_t depth = head - tail + 1u;
    if (depth > atomic_load_explicit(&note_event_high_water,
                                     memory_order_relaxed)) {
        atomic_store_explicit(&note_event_high_water, depth,
                              memory_order_relaxed);
    }
}

bool audio_pop_trigger(int8_t *instrument) {
    uint32_t tail = atomic_load_explicit(&note_event_tail,
                                         memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&note_event_head,
                                         memory_order_acquire);

    if (head == tail) {
        return false;
    }

    *instrument = note_event_queue[tail & (EVENT_QUEUE_SIZE - 1u)];
    atomic_store_explicit(&note_event_tail, tail + 1u,
                          memory_order_release);
    return true;
}

uint32_t audio_trigger_dropped_count(void) {
    return atomic_load_explicit(&note_event_dropped, memory_order_relaxed);
}

uint32_t audio_trigger_queue_high_water(void) {
    return atomic_load_explicit(&note_event_high_water,
                                memory_order_relaxed);
}
