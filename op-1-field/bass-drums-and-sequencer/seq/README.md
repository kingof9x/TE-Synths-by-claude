# clawd acid seq: a 303-style pattern sequencer for the OP-1 Field

`clawd acid seq.pack` adds a sequencer called **clawd-acid-seq** to the OP-1 Field's list of sequencers (synth only). It makes up
acid bass lines of up to 64 steps, in 64 types (notes, octaves, accents, note lengths and slides) and keeps **one on every key**, the way
the OP-1's finger sequencer does: the key you hold is the pattern that plays, and another key changes to its pattern
without stopping the line. It is built for [open-field](https://github.com/LaP0573/open-field)'s level 5 sequencer
interface and needs the open-field base pack installed. It was written to drive the **clawd acid rain** engine, but it
plays any synth engine.

It works the way the Sting manual describes such a generator, not the way Sting is built: no code, name, look or
other material from if-tah's devices was used or opened. The generator and player are written from scratch here.

## How it plays

- **24 keys, 24 patterns.** Every key holds its own pattern. A new unit has a different one on every key already.
- **Hold** (the default play mode): hold a key and its pattern plays, starting on the next 16th of the OP-1's
  clock. Press another key while it plays and the line changes to that key's pattern. Let that key go with the
  first still down and the first key's pattern comes back. Let go of every key and it stops.
- **Latch**: tap a key and its pattern plays on its own; tap another to change; **shift + a key** stops it.
- **Change** says when another key takes over: **step** (the next 16th, at the place in the bar the first
  pattern had reached, so the groove carries on), **bar** (the pattern playing finishes its round first) or
  **start** (the next 16th, from the new pattern's first step).
- **Shift + a key** in hold mode chooses that key for the knobs without playing it, so you can make or change a
  pattern on one key while another plays.
- **Root.** The keys choose patterns, so the root is set by a knob: one note, C to B, for every key (C at first).
  Set root to **key** and each pattern plays from the note of the key you hold, as the first version did.
- The tempo is the OP-1's. When the tape starts, the line restarts in time with it.
- **Swing** works like the OP-1's: 50 is straight. Under 50 every second 16th comes late, over 50 it comes early, by up
  to a 32nd at 0 and 100. It keeps to the unit's own 16ths, whichever one the key was pressed on.
- One pattern plays at a time: a 303 line has one voice, so the finger sequencer's second hand has no part here.

How it talks to clawd acid rain, which needs no setting for it:

- **Accent**: accented steps are sent at velocity 100 or more, the others below 100, and clawd acid rain accents any note at 100 or more.
- **Slide**: a note whose length runs into the next step overlaps it, and clawd acid rain glides into the next note.
  A slide into the same pitch is a **tie**: the note goes on with no new attack.

## The page and the knobs

Along the top is a map of the chosen key's whole pattern, all of its steps up to 64, with a line every 16. The steps in
the picture below are lighter, and the one playing has an orange foot. The picture shows the pattern close up, as
rooftops that go past Clawd while Clawd hops from step to step: each step's height is its pitch (spread over the
pattern's own range), its width the note length, red steps are accented, a slope joins a slide to the next note and
water is a rest. The loop's end is joined to its start, where a dashed post stands. With direction on `rand` Clawd leaps
about the steps in sight, and the picture moves only when a leap goes out of it. The top right names the chosen key,
and the key playing when it is another one (`key g1  plays b1`).

![The clawd acid seq page](../docs/screens/seq.gif)

| Press | Does | With shift |
|---|---|---|
| **Blue** | **Undo** your last change to the patterns, up to five back | New patterns in **every** key |
| **Second** | Next page | The page before |
| **Third** | **Previous pattern**: brings back the pattern this key had before, up to five back | New **notes** only (notes and octaves) |
| **Red** | **New pattern** in the chosen key (every part that is not locked) | New **rhythm** only (note lengths, rests and accents) |

| Page | Blue | Second | Third | Red |
|---|---|---|---|---|
| **make** (the chosen key's own) | **type** 1–64: see below | **density** 0–100%: how many of the steps play (0% is the first step alone) | **steps** 1–64: loop length, up to four bars | **octaves**: the octave range (0, 0/+1, −1/+1, 0/+2, −1/+2) |
| **feel** | **accent** 0–100: how hard accents hit (0 = no accents) | **gate** 1–200%: note length; above about 120% long notes overlap and slide | **swing** 0–100: 50 straight, lower drags, higher rushes | **scale**: minor, phrygian, dorian, harmonic minor, minor pentatonic, blues, mixolydian, major, major pentatonic, lydian, locrian, chromatic |
| **play** | **root**: key, or C to B | **trans** −24 to +24 semitones | **dir**: forward, backward, pendulum, random | **jitter** 0–100: random skips, repeats and jumps back |
| **keys** | **change**: step, bar or start | **lock** (n a g o): keep notes, accents, gates, octaves when generating | **auto**: a new pattern into the key playing every 1, 2, 4, 8 or 16 bars (off by default) | **play**: hold or latch |

### The 64 types

| Types | Family | What it does |
|---|---|---|
| 1–8 | **free** | wanders over the scale, freest at 1 |
| 9–16 | **acid** | more and more classic acid: lots of root, fifths, octave jumps, off-beat accents, slides |
| 17–24 | **pulse** | stays on the root, with a turn at the end of each bar |
| 25–32 | **jump** | root and fifth, thrown between octaves (needs an octave range other than 0) |
| 33–40 | **climb** | runs up or down the scale, round and round |
| 41–48 | **arp** | chord tones in turn; every second bar moves to another chord |
| 49–56 | **riff** | a short figure repeated, with a note changed now and then |
| 57–64 | **call** | half a bar asks, the other half answers, differently in each bar |

From 17 on, the eight types of a family differ in rhythm and in how many steps their figure takes to come round (many
are not 4 or 8, so the figure shifts against the bar):

| Place in the family | Rhythm | Figure |
|---|---|---|
| 1st | `x.x.x.x.x.x.x.x.` eighths | 4 steps |
| 2nd | `..xx..xx..xx..xx` off the beat | 8 |
| 3rd | `x.xxx.xxx.xxx.xx` gallop | 6 |
| 4th | `x..x..x.x..x..x.` three, three, two | 3 |
| 5th | `x..x..x...x.x...` clave | 5 |
| 6th | `.xxx.xxx.xxx.xxx` the beat left out | 7 |
| 7th | `x..x.x..x.x..x.x` pushed, lots of slides | 8 |
| 8th | `xx..x..x.xx...x.` broken, short notes | 16 |

At 50% density a type from 17 on plays exactly its rhythm (and always the first step). Less thins it out, more fills
the gaps. Types 1 to 16 are the ones the first versions had.

Changing **type**, **density** or **octaves** reshapes the *same* pattern rather than replacing it. Turning density up
only adds notes; it never moves the ones already there. Type, density, steps and octaves are kept with each key, so
one key can hold a busy 64-step line and the next a sparse 4-step one. Everything (the knob values and the 24 keys'
patterns) is saved in `acid.bin` in the pack's own hidden folder about a second after you stop turning. Patterns
made by **auto** are kept for the session and saved with the next change you make by hand.

Changed in version 4: the knob presses above. Before, blue made a new pattern and the third and red knobs new notes and
a new rhythm.

Changed in version 2: up to 64 steps, 64 types, density as a percentage and swing around 50. An `acid.bin` from the
version before is read: every key keeps its pattern, density 12 of 16 becomes 75%, and swing 40 becomes 30 (as late as it
was). Going back to the older pack starts it from its first settings.

Changed from the first version: the eight slots and the slot knob are gone (the keys are the slots), **offset** is
gone, and an `acid.bin` written by the first version is not read (the pack starts from its first settings).

Not included: step-by-step editing of single notes, pattern chains, copying one key's pattern to another, two
patterns at once, and the arpeggio and counterpoint parts of the larger plugins.

## Install

Copy `clawd acid seq.pack` to the OP-1 Field's `packs` folder, alongside the open-field `base.pack`, in disk mode, then
restart. (In bootloader drive mode the same folder shows as `user/pk`.)

To remove it, delete `clawd acid seq.pack` from `packs` in disk mode and restart. If the unit won't start normally, hold
**help** while powering on: that start skips every pack, and disk mode still shows `packs` so you can delete it.

On the synth, open the sequencer list and pick **clawd-acid-seq**.

## Listen on a computer first

The [`midi/`](midi/) folder holds eighteen MIDI files made by the same code that runs on the OP-1 (`tests/run.sh`
writes them again into `tests/out/`). Drag them into any DAW onto a 303-style synth to hear what the generator
makes:

| File | What it is |
|---|---|
| `01_classic_type16.mid` to `08_blues_long_gates.mid` | four bars each, from C2, at different types, densities, scales, gates and swing |
| `09_type_1_to_16_morph.mid` | the same pattern, type turned from 1 to 16, one bar each |
| `10_new_pattern_every_bar.mid` | a new type-15 pattern every bar, as **auto 1** does |
| `11_keys_change_step.mid`, `12_keys_change_bar.mid` | 16 bars played over five keys' patterns from one root, with change set to step and to bar |
| `13_pulse_…` to `18_call_types_57_to_64.mid` | the families from 17 on: their eight types in turn, a 64-step pattern each, from the same seeds |

## Build and test

```bash
seq/build.sh <open-field checkout>
```

```bash
seq/tests/run.sh <open-field checkout>
```

`build.sh` copies this folder into the open-field checkout as `acid-seq/`, writes the card (`acid_seq_card.s`) and
builds `clawd acid seq.pack` with open-field's `pack_build.py build3` for OS 1.7.3. The checkout needs open-xy and its
Blackfin toolchain. `run.sh` needs a 32-bit capable `g++` (Debian/Ubuntu: `g++-multilib`).

## What was tested

| What | Result |
|---|---|
| Builds with open-field's `build3` for OS 1.7.3 | ✅ 28,368 bytes (built with the pinned Windows toolchain under Wine, which also rebuilt the pack before this one byte for byte) |
| Links only the base's helpers (no runtime calls such as memset or division) | ✅ |
| open-field's firmware-leakage check (`publish_check --forms-only`) | ✅ nothing found |
| Generator: same seeds give the same pattern; density only adds notes; locks keep their parts; values stay in range; the 64 types all differ, and 1 to 16 are as they were | ✅ on a computer |
| Player: no note started twice; every note ended; accents ≥ 100; slides overlap; loop length up to 64, directions, swing both ways and with no drift, auto timing; jitter and random direction run 32 bars cleanly | ✅ on a computer |
| Keys: 24 different patterns at first; a second key changes the pattern and letting it go brings the first back; change step, bar and start; a shorter pattern joined past its end; root key and fixed root | ✅ on a computer |
| Pack callbacks: hold and latch, shift + key choosing without playing, each key's own values, the knobs and pages, generate into one key and into all, undo and previous pattern five deep, locks, `acid.bin` saved and read back, a damaged file ignored, the version before's file read, switching off | ✅ on a computer, with the base's helpers stood in |
| MIDI files of generated lines | ✅ written; listen to judge |
| **On the OP-1 Field itself** | ❌ **Not tested**: the sound, the timing, the page, the knobs, how the firmware hands keys and the clock to a pack sequencer |
| Accent and slide reaching clawd acid rain on the unit | ❌ **Not tested** |

## Files

- `seq_core.h`: the generator and step player (no OP-1 code; shared with the tests)
- `acid_seq.cpp`: the open-field callbacks: keys, clock ticks, knobs, page, settings file
- `recipe.json`, `acid_seq_card.s` (generated), `build.sh`, `clawd acid seq.pack` (built)
- `tests/host_test.cpp`, `tests/run.sh`
