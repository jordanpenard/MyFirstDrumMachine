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
| Momentary push buttons | 9 | 8 for beat/step, 1 for menu. Large, tactile, ideally with built-in LEDs. |
| OLED display | 1 | 0.96" 128x64 I2C SSD1306 OLED display to show active pattern, step playhead, BPM, and instrument track. |
| Speaker | 1 | Small 4 Ω speaker (3 W) driven by tiny amp (MAX98357A). |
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
| Menu push buttons | GP12 | Push to enter / validate, long press to change mode. |
| I2C Display (SDA, SCL) | GP14 (SDA), GP15 (SCL) | I2C bus for the SSD1306 0.96" OLED display. |
| I2S Amp (MAX98357A) | GP16 (BCLK/SCK), GP17 (LRCLK/WS), GP18 (DIN) | Audio output via DMA-driven I2S to MAX98357A (GAIN and SD left floating for default mono mode). |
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

1. Read all 9 buttons (debounced).
2. Update display(s) and LEDs based on current mode.
3. If in sequencer mode, advance the step pointer at the current BPM and trigger instrument voices.
4. Mix active voices and output to the speaker.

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

### Menu button

| Mode | Action | Operation |
|---------|------|------|
| Instrument mode | Short press | Nothing |
| Instrument mode | Long press | Go to Sequencer mode |
| Sequencer mode | Short press | Change instrument track |
| Sequencer mode | Long press | Go to Settings menu |
| Settings menu | Short press | Change setting item |
| Settings menu | Long press | Go to Instrument mode |

The 8 beat buttons are the interface for each mode.

### I2C Display

Shows the active 8-step pattern, which instrument is selected, and the current step/playhead. For an OLED, a graphical step grid works well; for a small TFT, color-coded blocks per instrument.

Text should be large and minimal. Icons > words where possible.

### Speaker & I2S Amplifier (MAX98357A)

- Driven by a MAX98357A I2S amplifier module connected via GPIO 16 (SCK), 17 (WS), and 18 (SD).
- High-quality 16-bit PCM drum samples baked directly into flash memory (`.rodata`), consuming zero SRAM and delivering crisp audio output.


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

- Polyphony up to 16 simultaneous voices across 8 instrument tracks with sample-accurate mixing.
- 8 flash-baked PCM drum instruments: Kick, Snare, Hi-Hat Closed, Hi-Hat Open, Clap, Rimshot, Tom High, Tom Low.
- External I2S DAC / amplifier module (**MAX98357A**) driven via I2S (BCLK=GP16, LRCLK=GP17, DIN=GP18).

---

## Roadmap

**Phase 1 — MVP (this spec)**
- [ ] Hardware prototype: Pico 2 + 9 buttons + 1 SPI display + speaker.
- [ ] Mode 1: Instrument play mode (press beat button → sound).
- [ ] Mode 2: 8-step sequencer, fixed BPM, per-instrument step toggles, LED/display playhead and active beats.
- [ ] Debounce, menu long press changes modes, menu short press changes instrument in sequencer mode, no settings yet.

**Phase 2 — Add settings menu**
- [ ] Adjustable BPM.
- [ ] Change sounds library (TR-909, TR-505, CR-78, ...).
- [ ] Volume/gain adjustment.

**Phase 3 — Expansion**
- [ ] Accent track (accented steps play louder/different timbre).

---

## Software Stack

The plan is to **write the software before the hardware** for the Raspberry Pi Pico 2. This lets you develop and test the sequencer logic, menu system, and audio on the Pico (or even on a PC) before committing to a PCB or soldered build.

The firmware is fully implemented in C/C++ using the Raspberry Pi Pico SDK, running a dual-core architecture (Core 0 for UI/sequencer polling, Core 1 for DMA-driven I2S audio rendering daemon).

---

## Getting Started

1. **Set up Pico SDK** for the Raspberry Pi Pico 2.
2. **Write the software first** — implement Mode 1 (instrument play) and Mode 2 (8-step sequencer) in C, testing on the Pico over USB power. No hardware controls are needed yet; you can simulate buttons/encoders in code.
3. **Prototype the hardware** on a breadboard once the software logic is stable (9 buttons, I2C display, speaker).
4. **Design and 3D print the enclosure** to hold the Pico, internal rechargeable battery, controls, and display(s).
5. **Update this README** as decisions are made (pinout, display model, audio circuit, battery type/size).

---

## Contributing

This is a personal hobby project, but suggestions are welcome. Because the end user is a 2-year-old, keep changes:

- **Simple** (fewer concepts is better),
- **Durable** (no fragile menus a child can get stuck in),
- **Fun** (lights, sounds, instant feedback).

---

## License

Unlicensed — personal hobby project. Feel free to learn from or reuse anything here.



## Building and Flashing Firmware

We provide a convenient top-level **Makefile** to automate checking prerequisites, setting up the SDKs, building, and flashing via `picotool` (without needing to press or hold the BOOTSEL button).

### Quick Start with Makefile
1. **Build the firmware**:
   ```bash
   make build
   ```
   *(This checks dependencies, clones/initializes the Pico SDK and pico-extras if missing, downloads the TR-909 WAV samples, and compiles the project).*

2. **Flash to Pico 2 automatically**:
   ```bash
   make flash
   ```
   *(This reboots your Pico 2 into flash mode via USB and loads the binary automatically without holding BOOTSEL).*

3. **Clean build artifacts**:
   ```bash
   make clean
   ```
