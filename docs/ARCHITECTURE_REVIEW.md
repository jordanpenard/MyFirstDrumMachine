# Architectural Review — after Tasks 1–11

Status: proposal only. No refactor is implemented here; each step below
is intended as its own small, reviewable, hardware-testable change.

## Current module map

| Module | Owns | Core |
|---|---|---|
| `main.c` | init order, main loop pacing, display polling, diagnostics report | 0 |
| `inputs.c` | buttons/debounce, mode state machine, selected track, pattern editing | 0 |
| `leds.c` | LED GPIOs + LED state; flash request queues | 0 (requests from both) |
| `display.c` | SSD1306, dirty-state rendering | 0 |
| `audio.c` | I2S/DMA buffers, voice pool, sequencer clock polling, mixing, diagnostics | 1 |
| `sequencer_clock.h` | pure deadline scheduler | 1 (logic host-tested) |
| `voice_allocator.h` | pure voice-stealing policy | 1 (logic host-tested) |
| `audio_mix.h` | pure gain/saturation | 1 (logic host-tested) |
| `shared.c/h` | pattern bitmasks, note trigger queue, BPM/step/kit/running globals | both |
| `config.h` | pins, audio, timing, diagnostics, power constants | — |
| generated `samples.h` | sample data, icons, instrument collections | — |

The pure-logic headers extracted during Tasks 2, 5 and 7 are the
pattern to continue: policy in host-testable headers, hardware and
state ownership in the `.c` files.

## Cross-core ownership (current, after Tasks 1–4)

| State | Writer | Reader | Mechanism |
|---|---|---|---|
| LED state/GPIO | Core 0 | Core 0 | flash requests via per-core SPSC queues |
| Pattern masks | Core 0 | Core 1 + 0 | `_Atomic uint8_t` per instrument |
| Note triggers | Core 0 | Core 1 | atomic SPSC queue, drop-and-count |
| `active_step` | Core 1 | Core 0 | `volatile uint8_t` |
| `bpm` | Core 0 (future UI) | Core 1 + 0 | `volatile uint16_t` |
| `active_collection` | Core 0 | Core 1 + 0 | `volatile uint8_t` |
| `sequencer_running` | Core 0 | Core 1 | `volatile bool` |
| Master gain | Core 0 | Core 1 | `_Atomic uint32_t` |
| Diagnostics counters | Core 1 | Core 0 | `_Atomic uint32_t` mirrors |

The four `volatile` globals are the remaining inconsistency. They are
single-byte/word values with one writer each, so they work in
practice on Cortex-M33, but `volatile` gives no atomicity or ordering
guarantees in C11. Making them `_Atomic` with relaxed ordering (like
the pattern masks) is a mechanical, low-risk change.

## Issues worth fixing (small, in order)

1. **LED base mask desync (behaviour bug).** `cycle_track()` and mode
   switching call `led_set_base_mask(0)`, so in sequencer mode the
   LEDs do not show the selected track's pattern until steps are
   toggled. Fix: on entering sequencer mode / changing track, set the
   base mask from `track_pattern_get(selected_track)`; on entering
   play mode, clear it. Files: `inputs.c` only.
2. **Atomics for the remaining shared globals** (above). Files:
   `shared.h/c`, call sites in `inputs.c`, `audio.c`, `display.c`,
   `main.c`. Mechanical; do it before BPM becomes user-adjustable.
3. **Display input consistency.** `display_update()` takes
   mode/track/step/pattern as parameters but reads `bpm` and
   `active_collection` as globals. Pass a small `display_state_t`
   snapshot struct instead. Files: `display.h/c`, `main.c`.
4. **`audio.c` is doing four jobs** (I2S buffers, voices, sequencer
   polling, diagnostics). It is still manageable (~400 lines), but
   the next feature that touches it should first extract
   `sequencer.c` (clock + pattern triggering + playhead) so the
   audio engine only renders voices and buffers. Do not extract
   speculatively before that feature exists.

## Future features: where they land

- **Adjustable BPM**: UI in `inputs.c` settings mode writes the
  (by then atomic) `bpm`; scheduler already samples BPM at step
  boundaries and the display already dirty-checks it. No audio
  changes needed.
- **Master volume control**: `audio_set_master_gain_q8()` already
  exists; wire a settings item or encoder to it. Persist with
  settings (below).
- **Per-instrument volume / velocity**: scale the per-voice gain in
  `voice_start()` (`audio.c`); mixing stage unchanged.
- **Multiple patterns**: change `track_patterns[NUM_INSTRUMENTS]`
  to `track_patterns[NUM_PATTERNS][NUM_INSTRUMENTS]` (still atomic
  masks, Core 0 writes, Core 1 reads the active pattern index —
  itself an atomic). Pattern switching quantised to bar boundary
  belongs in the sequencer poll, not the UI.
- **Additional sound collections**: already data-driven via the
  generated `instrument_collections`; adding one is a
  `wav2header.py` change plus icons. Watch flash size — samples are
  the dominant consumer.
- **Persistent settings** (BPM, volume, patterns, kit): a new
  Core 0-only `settings.c` writing a versioned, CRC-checked struct
  to a reserved flash sector, written on change with debounce
  (flash wear), loaded at boot before Core 1 launch. Never write
  flash from Core 1 (XIP stall would glitch audio).
- **Additional playback modes**: extend the `inputs.c` mode state
  machine; keep mode state Core 0-only and communicate to Core 1
  only through the existing shared atomics/queues.

## Proposed sequence

1. LED base-mask fix (bug, `inputs.c`).
2. Shared globals to `_Atomic` (mechanical).
3. `display_state_t` snapshot (small interface cleanup).
4. Settings mode UI for BPM + master volume (uses existing APIs).
5. Persistent settings module.
6. Multiple patterns, then extract `sequencer.c` if it grows.

Explicitly not proposed: a graphics framework, an RTOS, dynamic
allocation, or splitting modules that are not yet causing pain.
Memory stays static and predictable; the real-time path (Core 1)
stays free of I2C, flash writes, printf and locks.
