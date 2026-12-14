# Pico Drum Machine

A battery-powered, standalone drum machine built around the **Raspberry Pi Pico 2**, designed to be two things at once:

1. A **toy for a 2-year-old** — big buttons, instant sounds, flashy lights, tough enough to survive enthusiastic play.
2. A **simple but usable drum machine** — an 8-step step sequencer (4 beats + 4 half-beats per bar) that plays loops at a fixed tempo, with menus to pick instruments and patterns.

This README is the project spec. As features are added, this document should be updated to reflect the current design.

---

## Table of Contents

- [Vision & Goals](#vision--goals)
- [Hardware](#hardware)
- [Software Concept](#software-concept)
- [User Interaction](#user-interaction)
- [The Beat Grid](#the-beat-grid)
- [Audio](#audio)
- [Roadmap](#roadmap)
- [Software Stack](#software-stack)
- [Getting Started](#getting-started)
- [Contributing](#contributing)
- [License](#license)

---

## Vision & Goals

| Goal | What it means |
|------|---------------|
| **Toddler-friendly** | Big, colorful buttons. Press a button → hear a drum. No screens of text to read. Lights flash on each step so a child can see the rhythm. |
| **Usable drum machine** | Real step-sequencer logic: program beats per instrument, loop at a fixed BPM, switch instruments, adjust tempo later. |
| **Standalone** | Runs on batteries, has its own speaker, needs no computer or phone to operate. |
| **Simple & hackable** | Built on Raspberry Pi Pico 2 with through-hole-friendly parts where possible, so it can be extended (more buttons, MIDI out, etc.). |

**Out of scope for now:** 16th-note (1/4 beat) resolution, song mode / chaining patterns, sample loading from SD card, USB MIDI, replaceable batteries (the final unit uses an internal rechargeable cell charged via USB).

---

## Hardware

### Bill of Materials

| Item | Qty | Notes |
|------|-----|-------|
| Raspberry Pi Pico 2 (RP2350) | 1 | Main controller. Dual-core ARM, plenty of PWM/PIO for audio and LEDs. |
| Momentary push buttons | 8 | Beat/step buttons. Large, tactile, ideally with built-in LEDs. |
| Rotary encoder with push button | 2 | One for navigation/selection, one for values or menu; push = enter/validate. |
| SPI display | 1–2 | e.g. 0.96"–1.3" SPI OLED (SSD1306) or color TFT (ST7789). One to show the active pattern/step, optional second for BPM/instrument/menu. |
| Speaker | 1 | Small 8 Ω speaker (0.25–1 W) driven by Pico PWM or a tiny amp (LM386 / MAX98357A). |
| LEDs | 8 | One per beat button (optional if buttons have built-in LEDs). No separate power LED. |
| Resistors | — | Current limiting for LEDs (~220 Ω–1 kΩ), pull-ups for buttons/encoders. |
| Rechargeable battery (internal) | 1 | Type and size TBD; will be mounted inside the 3D-printed enclosure. |
| USB-C power (for development) | 1 | Used to power the Pico during software-first development before the battery is fitted. |
| On/off switch | 1 | Physical slide or toggle switch to cut power when not in use. |
| Enclosure | 1 | 3D printed by you; sized to hold the Pico, battery, controls, and display(s). |

### Proposed Pinout

TBD once the display and audio driver are chosen. Suggested assignment (RP2350 GPIO numbers, subject to change):

| Function | GPIO | Notes |
|----------|------|-------|
| Beat buttons 1–8 | GP0–GP7 | Inputs with pull-ups; each toggles its step. |
| Rotary encoder A (CLK/DT) | GP8, GP9 | Encoder 1. |
| Rotary encoder B (CLK/DT) | GP10, GP11 | Encoder 2. |
| Encoder push buttons | GP12, GP13 | Push = enter / validate. |
| SPI display (SCK, MOSI, CS, DC, RST) | GP14–GP18 | Shared SPI bus; separate CS per display if two are used. |
| Speaker PWM | GP19 | Audio output (PWM or PCM via PIO). |
| Step LEDs | GP20–GP27 | One LED per step (optional). |
| On/off switch | — | Cuts power to the whole board; not a GPIO. |

*Display type, audio amplifier, and final GPIO mapping are still to be decided (TBD).*

### Power & Battery

- **Development:** Powered via **USB-C** from a computer or USB power bank while the software is being written first.
- **Final:** Internal **rechargeable battery** (type and size TBD — e.g., LiPo or LiFePO4) mounted inside the 3D-printed enclosure, with a charging circuit TBD.
- A physical **on/off switch** cuts power to the whole board when not in use.
- Battery life target: several hours of intermittent play.


---

## Software Concept

The firmware runs a single main loop with a state machine switching between modes. Timing-critical audio and step sequencing run on a hardware timer / interrupt so the UI never stutters.

### Core Loop

1. Read all 8 buttons (debounced).
2. Read both rotary encoders (incremental position + push events).
3. Update display(s) and LEDs based on current mode.
4. If in sequencer mode, advance the step pointer at the current BPM and trigger instrument voices.
5. Mix active voices and output to the speaker.

### Mode 1 — Instrument Play Mode (MVP)

"The toy mode."

- Press any of the 8 buttons → immediately play the corresponding instrument sound.
- Each button can be assigned a different instrument (kick, snare, hi-hat, clap, …).
- LEDs flash briefly on press.
- No sequencing; just instant gratification for a toddler.

### Mode 2 — Step Sequencer Mode (MVP)

"The drum machine mode."

- Select an instrument (track) using a rotary encoder.
- The 8 buttons toggle steps on/off for that instrument (lit = active, dark = inactive).
- The sequencer loops the 8 steps at a **fixed BPM** (e.g., 120 BPM), playing active steps.
- A playhead LED/display indicator shows which step is currently playing.
- Press encoder push to enter menu / validate changes (exit to instrument mode, or go to settings menu once BPM adjustment exists).


---

## User Interaction

### 8 Beat Buttons

The 8 buttons map to an **8-step eighth-note grid**:

| Step | Button | Musical position |
|------|--------|------------------|
| 1 | Button 1 | Beat 1 (downbeat) |
| 2 | Button 2 | 1 & (half beat / upbeat) |
| 3 | Button 3 | Beat 2 |
| 4 | Button 4 | 2 & |
| 5 | Button 5 | Beat 3 |
| 6 | Button 6 | 3 & |
| 7 | Button 7 | Beat 4 |
| 8 | Button 8 | 4 & |

There are **no 16th-note (1/4 beat) steps**, keeping the interface simple enough for a child while still covering common rock/pop patterns (kick on 1 and 3, snare on 2 and 4, hi-hats on the &s, etc.).

Each button toggles its step for the currently selected instrument. A lit LED above/beside the button shows the step is active.

### 2 Rotary Encoders with Push

| Encoder | Turn | Push |
|---------|------|------|
| Encoder 1 | Select instrument / track | Enter menu / validate selection |
| Encoder 2 | Navigate menu / adjust value (future: BPM) | Confirm / back |

Exact mapping TBD in code; one encoder focuses on "what instrument am I editing," the other on "what am I changing about it."

### SPI Display(s)

- **Display 1 (required):** Shows the active 8-step pattern, which instrument is selected, and the current step/playhead. For an OLED, a graphical step grid works well; for a small TFT, color-coded blocks per instrument.
- **Display 2 (optional):** Shows BPM, menu titles, instrument names, or accent-track status.

Text should be large and minimal. Icons > words where possible.

### Speaker

- Driven directly by Pico PWM (square/tone) for MVP, or via a small amplifier module for louder output.
- Sounds are simple synthesized voices (square/triangle waves with envelope) so no SD card or sample storage is needed.
- Volume control via PWM duty or a hardware potentiometer (TBD).


---

## The Beat Grid

```
Position:   1     1 &     2     2 &     3     3 &     4     4 &
Button:     [1]   [2]     [3]   [4]     [5]   [6]     [7]   [8]
Step:       ↓     ↑       ↓     ↑       ↓     ↑       ↓     ↑
```

- 8 steps per loop = one bar of 4/4 at eighth-note resolution.
- Fixed BPM in MVP; adjustable BPM is a planned future feature.

---

## Audio

- Monophonic or limited polyphony (e.g., 2–4 simultaneous voices) depending on CPU headroom.
- Synthesized drum voices: kick (sine decay), snare (noise burst), hi-hat (noise/click), clap, tom.
- No external DAC; Pico PWM filtered with a simple RC low-pass, or an I2S amp if audio quality needs improvement.

---

## Roadmap

**Phase 1 — MVP (this spec)**
- [ ] Hardware prototype: Pico 2 + 8 buttons + 2 encoders + 1 SPI display + speaker.
- [ ] Mode 1: Instrument play mode (press button → sound).
- [ ] Mode 2: 8-step sequencer, fixed BPM, per-instrument step toggles, LED/display playhead.
- [ ] Debounce, menu enter/validate via encoder push.

**Phase 2 — Polish**
- [ ] Adjustable BPM (encoder 2).
- [ ] Instrument selection (kick/snare/hat/clap/tom/…).
- [ ] Save/load patterns in Pico flash.

**Phase 3 — Expansion**
- [ ] Accent track (accented steps play louder/different timbre).
- [ ] Second SPI display for BPM/menu.
- [ ] Swing/shuffle feel.
- [ ] More outputs: MIDI over USB, trigger outs for modular gear.

---

## Software Stack

The plan is to **write the software before the hardware**, starting with **MicroPython** on the Raspberry Pi Pico 2. This lets you develop and test the sequencer logic, menu system, and audio on the Pico (or even on a PC) before committing to a PCB or soldered build.

MicroPython was chosen because:
- Fast iteration — no compile/flash cycle for every tweak.
- Plenty fast enough for an 8-step sequencer at eighth-note resolution.
- Easy to adjust for a toddler-friendly toy (big buttons, instant sounds, flashing LEDs).

If latency or audio quality later proves limiting, the logic can be ported to the C/C++ Raspberry Pi Pico SDK, which offers lower-level PWM/PIO control. This repo will contain firmware source under `/firmware` once development begins.

---

## Getting Started

1. **Set up MicroPython** on the Raspberry Pi Pico 2 (flash the UF2, grab Thonny or `mpremote`).
2. **Write the software first** — implement Mode 1 (instrument play) and Mode 2 (8-step sequencer) in MicroPython, testing on the Pico over USB-C power. No hardware controls are needed yet; you can simulate buttons/encoders in code.
3. **Prototype the hardware** on a breadboard once the software logic is stable (8 buttons, 2 encoders, SPI display, speaker).
4. **Design and 3D print the enclosure** to hold the Pico, internal rechargeable battery, controls, and display(s).
5. **Update this README** as decisions are made (pinout, display model, audio circuit, battery type/size).

No code exists yet — this README is the starting point.

---

## Contributing

This is a personal hobby project, but suggestions are welcome. Because the end user is a 2-year-old, keep changes:

- **Simple** (fewer concepts is better),
- **Durable** (no fragile menus a child can get stuck in),
- **Fun** (lights, sounds, instant feedback).

---

## License

Unlicensed — personal hobby project. Feel free to learn from or reuse anything here.

