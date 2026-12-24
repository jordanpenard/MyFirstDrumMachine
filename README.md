# Pico Drum Machine

A battery-powered, standalone drum machine built around the **Raspberry Pi Pico 2**, designed to be two things at once:

1. A **toy for a 2-year-old** — big buttons, instant sounds, flashy lights, tough enough to survive enthusiastic play.
2. A **simple but usable drum machine** — an 8-step step sequencer (4 beats + 4 half-beats per bar) that plays loops at a fixed tempo, with menus to pick instruments and patterns.

This README is the project spec. As features are added, this document should be updated to reflect the current design.

---

## Vision & Goals

| Goal | What it means |
|------|---------------|
| **Toddler-friendly** | Big, colorful buttons. Press a button → hear a drum. No screens of text to read. Lights flash on each step so a child can see the rhythm. |
| **Usable drum machine** | Real step-sequencer logic: program beats per instrument, loop at a fixed BPM, switch instruments, adjust tempo later. |
| **Standalone** | Runs on batteries, has its own speaker, needs no computer or phone to operate. |
| **Simple & hackable** | Built on Raspberry Pi Pico 2 with through-hole-friendly parts where possible, so it can be extended (more buttons, MIDI out, etc.). |

**Out of scope for now:** 16th-note (1/4 beat) resolution, song mode / chaining patterns, sample loading from SD card, USB MIDI.

---

## Hardware

### Bill of Materials

| Item | Qty | Notes |
|------|-----|-------|
| Raspberry Pi Pico 2 (RP2350) | 1 | Main controller. Dual-core ARM, plenty of PWM/PIO for audio and LEDs. |
| Momentary push buttons | 9 | 8 for beat/step, 1 for menu. Large, tactile, ideally with built-in LEDs. |
| OLED display | 1 | 0.96" 128x64 I2C SSD1306 OLED display to show active pattern, step playhead, BPM, and instrument track. |
| Speaker | 1 | Small 4 Ω speaker (3 W) driven by tiny amp (MAX98357A). |
| LEDs | 8 | One per beat button (optional if buttons have built-in LEDs). |
| 2N3904 transistors | 8 | One per LED. |
| 2.2k resistors | 8 | Transistor base resistor. |
| LiPo Battery | 1 | I picked a 1200mAh. |
| Adafruit bq25185 | 1 | Battery charger. |
| On/off switch | 1 | Physical slide or toggle switch to cut power when not in use. |
| Enclosure | 1 | 3D printed by you; sized to hold the Pico, battery, controls, and display(s). |

### Proposed Pinout

| Function | GPIO | Notes |
|----------|------|-------|
| I2C Display (SDA, SCL) | GP0 (SDA), GP1 (SCL) | I2C bus for the SSD1306 0.96" OLED display. |
| I2S Amp (MAX98357A) | GP2 (BCLK/SCK), GP3 (LRCLK/WS), GP4 (DIN) | Audio output via DMA-driven I2S to MAX98357A (GAIN and SD left floating for default mono mode). |
| Step LEDs | GP5–GP12 | One LED per step (optional). |
| Menu push buttons | GP27 | Push to enter / validate, long press to change mode. |
| Beat buttons 1–8 | GP16–GP22,GP26 | Inputs with pull-ups; each toggles its step. |
| On/off switch | — | Cuts power to the whole board; not a GPIO. |

### LEDs wiring

- LED outputs from the pico are going to the base of each transistor via a 2.2k resistor.
- All transistor's emitter go to GND.
- Each LED's cathode (`-`) goes to a transistor's collector.
- LED's annode (`+`) goes to 5V. The buttons we're using have a built-in current limiting resistor already.

### Buttons wiring

- One side of all the buttons goes to GND.
- The other side goes to each respective pico inputs.

### Power handling

- The bq25185's USB port will be the only exposed USB port.
- Power distrubution to the pico from usb and battery will be handled by the bq25185.
- A micro usb cable will be connected to the bq25185 and plugged onto the pico to deliver power and data.

---

## Software Concept

The firmware runs a dual-core design: Core 0 handles buttons, LEDs and the display; Core 1 runs the audio engine and step sequencer against absolute deadlines, so the UI never stutters. Cross-core state uses C11 atomics and lock-free SPSC queues (see `docs/ARCHITECTURE_REVIEW.md`).

### Core Loop

Core 0 loop:
1. Read all 9 buttons (debounced).
2. Update display and LEDs based on current mode (display redraws only when visible state changes).

Core 1 loop:
3. If in sequencer mode, trigger steps at the current BPM (deadline-based, no drift).
4. Mix active voices (up to 8, with voice stealing) and output via I2S DMA.

Audio runs on Core 1 (`AUDIO_ON_CORE1` is defined in the build).

### Mode 1 — Instrument Play Mode (MVP)

"The toy mode."

- Press any of the 8 buttons → immediately play the corresponding instrument sound.
- Each button can be assigned a different instrument (kick, snare, hi-hat, clap, …).
- No sequencing; just instant gratification for a toddler.

### Mode 2 — Step Sequencer Mode (MVP)

"The drum machine mode."

- Select an instrument (track) with a short press of the menu button.
- The 8 buttons toggle steps on/off for that instrument (lit = active, dark = inactive).
- The sequencer loops the 8 steps at a **fixed BPM** (e.g., 120 BPM), playing active steps.
- A playhead LED/display indicator shows which step is currently playing.
- Long-press the menu button to return to instrument play mode. LEDs show the selected track's pattern, with the playhead flashing each step.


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

| Mode | Action | What it does |
|---------|------|------|
| Instrument mode | Short press | Change instrument set |
| Instrument mode | Long press | Go to Sequencer mode |
| Sequencer mode | Short press | Change instrument track |
| Sequencer mode | Long press | Go to Instrument mode |

There is no settings menu yet; BPM is fixed (adjustable BPM and volume are planned, Phase 2).

The 8 beat buttons are the interface for each mode.

### I2C Display

Shows the active 8-step pattern, which instrument is selected, and the current step/playhead. For an OLED, a graphical step grid works well.

Text should be large and minimal. Icons > words where possible.

### Speaker & I2S Amplifier (MAX98357A)

- Driven by a MAX98357A I2S amplifier module.
- High-quality 16-bit PCM drum samples baked directly into flash memory (`.rodata`), delivering crisp audio output.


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

- Polyphony up to 8 simultaneous voices across 8 instrument tracks with sample-accurate mixing.
- 8 flash-baked PCM drum instruments: Kick, Snare, Hi-Hat Closed, Hi-Hat Open, Clap, Rimshot, Tom High, Tom Low.
- External I2S DAC / amplifier module (**MAX98357A**) driven via I2S.

---

## Roadmap

**Phase 1 — MVP (this spec)**
- [x] Hardware prototype: Pico 2 + 9 buttons + 1 I2C SSD1306 display + speaker/MAX98357A.
- [x] Mode 1: Instrument play mode (press beat button → sound).
- [x] Mode 2: 8-step sequencer, fixed BPM, per-instrument step toggles, LED/display playhead and active beats.
- [x] Debounce, menu long press changes modes, menu short press changes instrument in sequencer mode, no settings yet.

**Phase 2 — Add settings menu**
- [ ] Settings menu.
- [ ] Adjustable BPM.
- [x] Change sounds library (two collections: LM-2/TR-505 and CR-78/MRK-2; short press in play mode cycles).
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
2. **Write the software first** — implement Mode 1 (instrument play) and Mode 2 (8-step sequencer) in C, testing on the Pico over USB power.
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
   *(This checks dependencies, clones/initializes the pinned Pico SDK and pico-extras if missing, downloads the WAV samples — resampled to 44.1 kHz at build time — and compiles the project. Missing samples fail the build; see `ALLOW_MISSING_SAMPLES` in `firmware/CMakeLists.txt`. Note `make clean` deletes the downloaded `firmware/wavs` folder.)*

2. **Flash to Pico 2 automatically**:
   ```bash
   make flash
   ```
   *(This reboots your Pico 2 into flash mode via USB and loads the binary automatically without holding BOOTSEL).*

3. **Clean build artifacts**:
   ```bash
   make clean
   ```

4. **Open the serial terminal**:
   ```bash
   make debug
   ```
