# Tendril

Quick-reference one-sheet: <https://michaeltietjen.github.io/tendril/> (source: [docs/index.html](docs/index.html)).

Custom firmware that turns a Teenage Engineering **SP-1** into a one-cable,
computer-free companion for **SHRUB** (Xfer) running on an **M-VAVE FM-1**.
It has three modes:

- **GLIDE**: a fader is a pitch ribbon. Slide it and SHRUB swoops between
  in-key notes.
- **STRUM**: buttons pick diatonic chords, and a fader strums them like an
  Omnichord.
- **GEN**: the SP-1 invents in-key melodies or chord changes, Marbles-style.
  SHRUB makes the sound; the SP-1 supplies the ideas.

MIDI goes out of the SP-1's **3.5 mm TRS jack** (the main path to the FM-1)
and **USB MIDI** at the same time, on **channel 1**. SHRUB listens OMNI, so
the channel doesn't matter.

> **Status: early hardware testing.** The first build has been flashed to
> one SP-1. It boots, enumerates over USB, and GLIDE was confirmed sending
> correct legato notes and CCs 5/74/71 over USB MIDI. TRS into the FM-1 is
> not working yet, and STRUM, GEN and the newer features (knobs pages,
> echo, LFO, arpeggiator) are host-tested only: 102 unit tests on a computer.
> See [What is untested](#what-is-untested).
>
> The SP-1 is an unreleased TE device. This is unofficial community
> firmware, not affiliated with Teenage Engineering, Xfer or M-VAVE.

---

## Controls

### Layout at a glance

The diagram is a logical map of the controls, not a to-scale drawing of the
case. F1–F4 are the faders from left to right.

```
                 F1            F2            F3            F4
            ┌───────────┬─────────────┬─────────────┬─────────────┐
   GLIDE    │ PITCH     │ GLIDE time  │ CUTOFF      │ RESONANCE   │
            │ ribbon    │ (CC 5)      │ (CC 74)     │ (CC 71)     │
            ├───────────┼─────────────┼─────────────┼─────────────┤
   STRUM    │ STRUM     │ SPREAD      │ CUTOFF      │ RESONANCE   │
            │ plate     │ 1–4 octaves │ (CC 74)     │ (CC 71)     │
            ├───────────┼─────────────┼─────────────┼─────────────┤
   GEN      │ DENSITY   │ RANGE       │ RANDOMNESS  │ REPEAT      │
            │           │             │             │ (déjà vu)   │
            └───────────┴─────────────┴─────────────┴─────────────┘

   Track buttons:    [ T1 ]     [ T2 ]     [ T3 ]     [ T4 ]     [ PLAY ]
                       ▲ track LED above each of T1–T4

   Side buttons:     [ VOL+ ]   [ VOL– ]   [ FWD ▲ ]  [ RWD ▼ ]   (rocker)

   Function:         [ •• ]     hold = settings (combos below);
                                hold 4 s alone = power off

               GLIDE      STRUM        GEN
   T1          range 1    I            loop 4
   T2          range 2    ii           loop 8
   T3          range 3    iii          loop 16
   T4          range 4    IV           FREEZE
   RWD ▼       –          V            slower
   VOL–        octave –   vi           melody ⇄ chords
   FWD ▲       re-strike  vii°         faster
   VOL+        octave +   QUALITY      TAP tempo
   PLAY        HOLD       LATCH        RUN / STOP

   •• + FWD / RWD   next / previous mode   (GLIDE → STRUM → GEN → …)
   •• + VOL+ / VOL– root up / down a semitone (plays the new root briefly)
   •• + T4 / T1     next / previous scale
   •• + PLAY        knobs page: MACROS → SOUND → FX → back to playing
   •• + T3          panic: all notes off (CC 123) + sustain off, stops GEN
   •• + T2          STRUM: arpeggiator off → up → down → up-down → random
                    other modes: LED brightness (dim / full)
   T1 + T4 (hold ~1.2 s)  reboot into the bootloader (for flashing)
```

**Hardware limit worth knowing.** Each of the two button groups is one
resistor ladder, so the SP-1 can read only **one button per group at a
time**. Group 1 is PLAY + T1–T4; group 2 is VOL± + FWD/RWD. You *can* hold a
chord on T1–T4 and press a side button. You *can't* hold two track buttons
together.

### Knobs pages (•• + PLAY, any mode)

Each press of **•• + PLAY** moves the four faders to the next page. The
buttons keep doing their mode jobs. While a page is up its number pulses
slowly on the track LEDs (1, 2 or 3); a fourth press returns the faders to
playing.

| Page | F1 | F2 | F3 | F4 |
|---|---|---|---|---|
| 1 MACROS | SHRUB Macro 1 (CC 16) | Macro 2 (CC 17) | Macro 3 (CC 18) | Macro 4 (CC 19) |
| 2 SOUND | Wavetable pos A (CC 20) | Wavetable pos B (CC 21) | Reverb mix (CC 91) | Delay mix (CC 94) |
| 3 FX | Echo amount | Echo time | LFO depth | LFO rate |

- **How knob CCs behave**: a fader sends its new value as soon as you move
  it. There's no pickup, so the SHRUB setting jumps to where the fader is.
- **Returning to playing**: the ribbon and strum plate take the faders from
  where they now sit, so nothing plays by itself.
- **Echo amount**: all the way down is off. Raising it gives 1 → 4 repeats,
  and each repeat keeps more of the volume (50% → 80%).
- **Echo time**: 1/16, 1/8 triplet, 1/8, dotted 1/8 or 1/4, at the shared
  tempo.
- **What gets echoed**: STRUM, GEN and arp notes. GLIDE is never echoed (it
  would smear the slides).
- **Echoes never cut a note you're holding.** A held strum string is
  re-plucked quieter, in place.
- **LFO depth**: all the way down is off. Raising it swings SHRUB's cutoff
  (CC 74) up to ±63 around your cutoff fader (F3 in GLIDE and STRUM). Turning
  it off puts the cutoff back where the fader is.
- **LFO rate**: one cycle per 4 bars, 2 bars, 1 bar, ½ bar, 1 beat or ½ beat.
- **Mode changes and panic** clear any echoes still waiting.

### Shared tempo

GEN's tempo (tap it with VOL+ in GEN, default 100 BPM) also drives the
echo, the LFO and the arpeggiator. If MIDI clock arrives over USB, the
tempo follows it in every mode.

### Shared settings

- **Root**: C at power-on. Change it with •• + VOL+/VOL–; every change plays
  the new root for 180 ms so you can hear where you are.
- **Scale**, 8 of them, cycled with •• + T4 / •• + T1: Major, Natural minor,
  Dorian, Mixolydian, Lydian, Harmonic minor, Major pentatonic, Minor
  pentatonic. In the pentatonic scales the chords come from the parent
  scale (major or minor), so you still get seven real chords.
- **Chord quality**: triad, 7th, sus4, add9 or open. STRUM's VOL+ cycles it,
  and GEN's chord mode uses it too. **Open** is a wide, guitar-style voicing:
  root, 5th, octave, then the 3rd above that (C open = C G C E). In STRUM
  the strings stay in pitch order across every spread; in GEN the chord
  moves as a block, so it keeps its open shape instead of being folded
  shut.

Settings live in RAM and reset to **C major, triads, GLIDE** at every power-on.

### GLIDE

- **F1 is the pitch ribbon.** Sliding it plays the scale note under it. When
  the note changes, the new Note-On goes out **before** the old Note-Off
  (legato), so SHRUB's GLIDE swoops instead of re-triggering.
- **Hysteresis**: the fader must travel 40% of a note-width past a boundary
  before the note changes, so a resting fader never chatters between two
  notes.
- **When notes stop**: a ribbon that stops moving releases its note after
  1.2 s. **PLAY = HOLD** latches it into a drone until you press PLAY again.
- **F2 sends SHRUB's GLIDE (CC 5) directly.** Entering GLIDE re-sends F2's
  position. Leaving GLIDE sends CC 5 = 0, so strums and generated notes
  don't smear.
- **Range and octave**: T1–T4 set the range to 1–4 octaves (default 2).
  VOL–/VOL+ move the bottom of the ribbon down or up an octave (default C3,
  range C1–C6).
- **FWD re-strikes** the current note without moving.
- **F3 / F4** send CUTOFF (CC 74) and RESONANCE (CC 71).

### STRUM

- **Choosing a chord**: hold a chord button (T1–T4 = I ii iii IV;
  RWD/VOL–/FWD = V vi vii°) and move **F1** across the "strings".
- **How strumming works**: the chord's notes are laid out low to high
  across F1 like harp strings, and each string you cross plucks in the
  direction you move. Sweep up for a low-to-high strum, down for
  high-to-low, or rock back and forth over one string. Faster strums are
  louder: velocity runs from about 50 to 127.
- **Spread**: F2 sets how many octaves the strings span (1–4). Each octave
  adds the chord's 3–4 tones, plus a top root.
- **Releasing and latching**: letting go of the chord button stops its
  notes. **PLAY = LATCH** keeps the chord selected after you let go, so you
  can tap a chord and strum with one hand. Notes then ring until the next
  chord, or until you turn LATCH off.
- **VOL+** cycles the chord quality: triad, 7th, sus4, add9, open. The
  track LEDs briefly show 1–4, and open shows as LED 1 blinking.
- **Arpeggiator (•• + T2)**: cycles off → up → down → up-down → random. The
  track LEDs flash the pattern number (1–4; dark = off).
  - While a chord is held, or latched, the arp plays its strings at the
    shared tempo, accenting the first note of each cycle.
  - **F1 becomes the arp speed**: 1/4, 1/8, 1/8 triplet, 1/16, 1/16 triplet
    or 1/32. F2 still sets the spread (how many octaves it climbs).
  - Releasing the chord stops it, unless LATCH is on.
- **Polyphony**: capped at 8 voices, SHRUB's limit. A 9th note releases the
  oldest one first.
- **F3 / F4** send CUTOFF / RESONANCE.

### GEN (generative)

- **Starting and stopping**: PLAY starts and stops. Stopping sends Note-Off
  for everything plus CC 123.
- **F1 DENSITY**: the chance that a step plays.
- **F2 RANGE**: how far melodies roam around the root, from about half an
  octave each side up to 2 octaves each side.
- **F3 RANDOMNESS**:
  - all the way down: stepwise motion near the last note;
  - middle: weighted toward the root, 3rd and 5th;
  - all the way up: any note in the scale.
- **F4 REPEAT** works like Marbles' DÉJÀ VU over a loop of 4/8/16 steps
  (T1/T2/T3):
  - down: always new;
  - middle: about a quarter of the steps change each pass, so the loop
    slowly mutates;
  - up: locked.

  **T4 = FREEZE** locks the loop whatever REPEAT says.
- **VOL– switches melody ⇄ chord changes.**
  - Melody steps are 1/4, 1/8 (default) or 1/16. Notes last 60% of a step.
  - Chord mode changes chord every 2 bars, 1 bar (default) or ½ bar, and
    holds each chord until the next one fires. Chord roots favour I, IV, V
    and vi; low randomness moves by fourths, fifths and steps. Chords are
    voice-led around middle C. RANGE adds a bass root, then a top root.
- **FWD / RWD** make steps faster or slower.

**Timing:**

- **Internal tempo** (default): 100 BPM. Set it with **VOL+ = tap tempo**
  (2+ taps, 40–240 BPM). On a single TRS cable this is the only option: the
  FM-1 has no TRS MIDI out, so it can't send clock to the SP-1.
- **Following USB MIDI clock**: if 24-PPQN clock arrives on the SP-1's USB
  port, GEN follows it, and Start / Continue / Stop run and stop it. It
  falls back to the internal tempo 0.5 s after the clock stops. **Catch:**
  the SP-1 and the FM-1 are both USB *devices*, so a USB cable between them
  does nothing. Clock from the FM-1 needs a USB host in the middle (a
  computer, an iPad, or a USB MIDI host box).
- **No clock out.** The SP-1 never sends MIDI clock. The FM-1 leads.

### LEDs

| Where | Meaning |
|---|---|
| Side column, top three LEDs | Mode: 1 = GLIDE, 2 = STRUM, 3 = GEN |
| Side column, bottom LED | GLIDE HOLD / STRUM LATCH on; GEN running (dim, flashing on each note) |
| Track LEDs, GLIDE | Range (1–4); the ribbon quarter of the sounding note also lights |
| Track LEDs, STRUM | Chord: I–IV solid on LEDs 1–4; V/vi/vii° blinking on LEDs 1–3 |
| Track LEDs, GEN | Running: loop position (blinks when FROZEN). Stopped: loop length (LED 1/2/3) + FREEZE on LED 4 |
| While •• is held | Track LEDs = scale number (1–4 solid, 5–8 blinking on LEDs 1–4); side column = root in binary (bottom LED = 1, C = all off, B = 1011) |
| After a change | Track LEDs briefly show the new value (range, quality, loop, rate, octave, arp pattern, knobs page) |
| Knobs page up | Track LED 1, 2 or 3 pulses slowly (MACROS, SOUND, FX) |
| Power on | A tendril grows: a light climbs the side column from the bottom, the track LEDs open from the middle out, then everything fades into the mode display (about 1 s; the controls already work) |
| Holding •• alone | After 2.5 s the track LEDs count down right to left while the side column pulses; let go to cancel |
| Power off | The reverse: the track LEDs fold inward, then the side column drains to the bottom LED, which fades last |

---

## Connecting to the FM-1 / SHRUB

1. Connect a **3.5 mm TRS-to-TRS cable** from the SP-1's jack to the FM-1's
   **TRS MIDI IN**.
2. SHRUB listens identically on USB and TRS MIDI. Leave its channel on
   OMNI (or set channel 1).

### TRS Type A vs Type B (read this)

The SP-1 drives its jack as **TRS Type A** (MMA standard): the ring sources
current and the tip carries data. That's what sp1-remote measured on
hardware, and it drove two different opto-isolated Type A inputs over a
plain TRS cable. The firmware drives **both** of the SP-1's tip pins
(P0.20 and P0.17) together with the ring current source, because one tip pin
proved too weak for a real opto input. That's also why this firmware isn't
built on feldd.

**Nobody has documented which TRS type the FM-1's MIDI IN expects.**

- **If it's Type A**, a plain TRS cable works.
- **If it's Type B** (Korg/Akai/Novation-style), you need a **Type A ↔ Type B
  adapter**, which swaps tip and ring. It does no harm to try the plain
  cable first. A wrong type just means SHRUB hears nothing; it doesn't damage
  either device.

**How to tell:** use GLIDE mode and slide F1.

- **SHRUB plays**: the type is right.
- **SHRUB is silent over TRS**:
  1. Connect the SP-1's USB to a computer and check in a MIDI monitor that
     notes come out over USB.
  2. If they do, the problem is the cable or the type: try an A↔B adapter.

### SHRUB-specific notes

- **Glide is set by the firmware.** The firmware *sets* SHRUB's GLIDE
  (CC 5) from F2 in GLIDE mode, and returns it to 0 when you leave GLIDE.
- **Glide in poly mode may not slide.** SHRUB runs up to 8 voices. Whether
  its glide slides between legato notes in poly mode, or only in a mono or
  legato voice mode, isn't documented. If GLIDE re-triggers instead of
  sliding, look for a mono/legato setting in SHRUB.
- **Other CCs**: SHRUB's macros (CC 16–19), wavetable positions (20/21),
  reverb (91) and delay (94) are on the knobs pages (•• + PLAY).

---

## Flashing

You'll use the **firmware utility** at [solderless.engineering](https://solderless.engineering)
in **Chrome or Edge** (WebSerial; Safari won't work).

1. Get `dist/tendril.bin` from this repo, or build it (below). Check
   its size and SHA-256 against the build output you were given.
2. **Enter the bootloader**:
   1. Power the SP-1 off.
   2. Hold **Track 1 + Track 4**.
   3. Plug in USB-C while still holding.
   4. Release once the **Track 1 LED** lights.
3. On the Solderless page, open **firmware utility**, then choose file →
   connect → flash.
4. The SP-1 reboots into this firmware. The USB device shows up as
   **"Tendril"**: a USB MIDI port plus a serial console.

Two things that look like failure but aren't (from sp1-remote's flashing
drill):

- **The serial port changes between bootloader and app mode.** Reload the
  Solderless page (⌘R) and reconnect after every reboot.
- **In bootloader mode the page shows dashes** for runtime fields like
  battery and faders. That's normal.

## Recovery

There is no reset pin, so read this **before** flashing:

- **Getting to the bootloader, from power-off:** hold **Track 1 + Track 4**
  while plugging in USB (above). The SP-1's ROM bootloader handles this,
  and no app firmware can break it.
- **Getting to the bootloader, from this firmware:** hold **Track 1 +
  Track 4 for about 1.2 s**. All four track LEDs light and the SP-1 resets
  into the bootloader. Notes are released first.
- **A known-good image to put back:** `sp1_looper.bin` from
  [chattock/sp1-tape-looper](https://github.com/chattock/sp1-tape-looper).
  This is the image feldd recommends, and the one sp1-remote used for its
  recovery drill. Or reflash whatever you ran before (e.g. your **Wakes**
  `.bin`).
- **Stock firmware is gone for good.** TE's original firmware isn't
  published, so there's no going back to it. That's already true for your
  unit.
- **Built-in safety:**
  - The app links above the TE bootloader (0x20000) and never writes flash.
    Settings are RAM-only, so it can't corrupt the bootloader or its
    settings page.
  - The watchdog is fed every 5 ms, so a hang reboots the SP-1 instead of
    wedging it.
  - SYSTEM_OFF is the only power-down path. The TRS ring current source is
    switched off first.
- **Power off**: hold **••** alone for 4 s. From 2.5 s the track LEDs count
  down; let go before they run out to cancel. Holding •• for a combo never
  powers off.

---

## What is untested

Everything below was **checked only in software**. Nothing has run on an SP-1.

- **Most of the firmware on real hardware.** Only boot, USB enumeration
  and GLIDE over USB MIDI have been seen working. It builds cleanly (63 KB, linked
  at 0x00020000) for sp1-remote's `stem_player` board definition. The board
  bring-up, ladder decode, LED driver, TRS driver and recovery paths are
  sp1-remote's code, which *is* hardware-proven, but not in this
  combination.
- **TRS into the FM-1 specifically**: Type A vs Type B (above) and whether
  the FM-1's input lights up with the SP-1's drive current.
- **SHRUB's response**: does glide work with legato in poly mode? Do CC 5
  values give a usable glide range?
- **Feel and tuning**, all constants chosen without hardware:
  - glide hysteresis (40%) and idle release (1.2 s);
  - strum hysteresis (35%) and the velocity curve;
  - the rail-sag compensation (1% / 2%, from feldd's measurements);
  - how the vol-ladder button names map to physical buttons (RWD/FWD/VOL±
    follow sp1-remote's and feldd's bench-confirmed order).
- **USB MIDI clock-in** (GEN following a host's clock) and USB MIDI note
  output. sp1-remote's USB MIDI has only ever *sent* CCs.
- **The new features on hardware**: the knobs pages, echo, LFO and
  arpeggiator are host-tested only. How SHRUB responds to a stream of
  CC 74 from the LFO (zipper noise or smooth) is unknown.
- **The light shows and the open chord** are host-tested only. The
  animations rely on the three LED levels (off, dim "ghost", on); with
  brightness on dim the ghost level may be hard to see.
- **Generative timing**: the control loop runs every 5 ms, so internal-tempo
  steps can jitter by up to ~5 ms.
- **Power-off and charging behaviour**: inherited unchanged from
  sp1-remote.

What *is* verified:

- `make -C tests/host test` passes: scales and chords, the voice cap and
  note-off bookkeeping, glide legato order and anti-chatter, strum direction
  and latching, GEN density/range/randomness/REPEAT/FREEZE, internal and
  external clock, tap tempo, mode switching (CC 123 on every change), panic,
  LED patterns, the knobs pages, echo timing/feedback/voice safety, the LFO
  range and rate-limit, all four arp patterns, and tempo following from
  USB clock.
- The firmware builds without warnings, and the vector table sits at
  0x00020000.

---

## Building from source

The toolchain is upstream Zephyr **v4.3.1** plus Zephyr SDK **0.17.4**,
the same pairing sp1-remote proved on hardware. It doesn't use the nRF
Connect SDK.

```sh
scripts/setup-toolchain.sh     # one time, ~3 GB: Homebrew tools, ~/zephyrproject, ~/zephyr-sdk-0.17.4
scripts/build.sh               # -> dist/tendril.bin (checks the 0x20000 link address)
make -C tests/host test        # host unit tests, plain cc
```

The repo path must not contain spaces: Zephyr's devicetree step splits on
whitespace.

### Layout

| Path | What |
|---|---|
| `firmware/src/companion.c` | Modes, button and fader routing, LEDs (pure) |
| `firmware/src/glide.c`, `strum.c`, `gen.c` | The three engines (pure) |
| `firmware/src/fx.c`, `arp.c` | MIDI echo + cutoff LFO, and the STRUM arpeggiator (pure) |
| `firmware/src/music.c` | Scales, quantiser, diatonic chords, hysteresis zones (pure) |
| `firmware/src/voices.c` | 8-voice cap, stealing, timed note-offs, all-notes-off (pure) |
| `firmware/src/midiq.c`, `midi_tx.c` | Ordered TX queue (CC-coalescing only) and drain thread |
| `firmware/src/midi_trs.c` | Two-pin TRS transmitter (sp1-remote) |
| `firmware/src/midi_usb.c` | USB MIDI out, plus real-time in for clock follow |
| `firmware/src/board_io.c` | Ladders, faders, LEDs, watchdog, charger, power, DFU (sp1-remote) |
| `firmware/src/main.c` | Control loop: function combos, rail-sag compensation, wiring |
| `boards/teenageengineering/stem_player` | SP-1 board definition (sp1-remote) |

### Why sp1-remote and not feldd

The task suggested basing this on feldd. After reading both, sp1-remote is
the base, for three reasons:

- **feldd can't be built from its public repo.** Its build needs an `sp1`
  board definition (from "marisko") that isn't published, plus the nRF
  Connect SDK.
- **feldd's TRS output is likely too weak for the FM-1.** It drives one tip
  pin. sp1-remote showed that opto-isolated Type A inputs (the normal kind)
  need both tip pins.
- **sp1-remote builds from public sources** on upstream Zephyr and is
  proven on hardware.

feldd's measurements still informed the rail-sag compensation and the
button-order notes.

## Credits and licences

This project's own code is MIT; see `LICENSE`.

- **[sp1-remote](https://github.com/mortenwagner/sp1-remote)** (Morten
  Wagner, MIT; `LICENSE-sp1-remote`): board definition, board I/O, TRS and
  USB MIDI drivers, fader logic, flashing and recovery procedure. Vendored
  from commit `5d82bc5`.
- **[feldd](https://github.com/bnjreece/feldd-sp1-firmware)** (MIT):
  rail-sag compensation constants and button-ladder findings.
- **chattock/sp1-tape-looper**, **ericlewis/sp1-midi**,
  **timknapen/SP-1-dev**, and the **Solderless** team: the SP-1 community
  work all of the above stands on.
