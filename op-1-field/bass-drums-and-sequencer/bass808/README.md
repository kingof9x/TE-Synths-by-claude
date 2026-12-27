# 808 bass

A boomy, melodic bass synth engine for the OP-1 Field, made as an
[open-field](https://github.com/LaP0573/open-field) pack. You play it like any
other synth, two octaves under the keys: the lowest F at octave 0 is 44 Hz, so the
keyboard starts in the bass and you can write lines across all of it. It is not a drum machine.

The sound is a pure sine wave tuned to the note. When a note starts, its pitch
jumps up and quickly falls back to the note (the "punch"), with an optional
click on top. The note then fades away by itself, so long, booming tails work
even when you hold a key. Drive adds distortion, and tone smooths the
distortion so it stays round instead of harsh. Slides between notes come from
the OP-1's own glide (portamento) in legato mode.

Everything here was written from scratch. There are no samples in it, and it
contains no code or sounds from any instrument maker or from Teenage
Engineering.

> **Status: built and tested on a computer only. It has not been tried on an
> OP-1 Field yet.** A clean build and passing computer tests do not prove it
> works on the unit. See "What has and hasn't been tested" below.

## What you need

- An OP-1 Field on OS 1.7.3 with open-field installed (its patched firmware
  and `base.pack`). open-field's [guide](https://github.com/LaP0573/open-field/blob/main/docs/guide.md)
  explains that part.
- The file `808 bass.pack`. A built copy sits in this folder (14,760 bytes,
  SHA-256 `df45e815af669a9797280b7b5b035474b931c0fa819c18a449b8c94761c33d49`),
  or build it yourself (below).

## Putting it on the OP-1 Field

You do these steps yourself; nothing in this folder touches the unit.

1. Put the OP-1 Field in disk mode, the same way you would to copy samples.
2. Open the `packs` folder on the OP-1 drive and copy `808 bass.pack` into it,
   next to `base.pack`.
3. Leave disk mode and restart the OP-1 Field.

To remove it, delete `808 bass.pack` from `packs` in disk mode and restart.
Sounds you saved with it then play silently (T1 says the engine is not on the
unit) until you put the pack back; nothing is lost.

## Playing it

- On a synth sound, hold **shift** and press **T1** to open the engine list.
  The list is alphabetical, so `808 bass` should be near the top (not yet
  checked on a unit). Pick it and play.
- Press **T1** to see its page: Clawd on a speaker, and four settings with their
  current values (values move when an LFO is moving them). Each note's punch
  throws Clawd up, and the floor shakes with the sound's own level.
- The four knobs change those settings. Hold **shift** to see and turn the
  other four.
- The OP-1's own envelope, play modes, glide, effects and LFOs work as on any
  other engine.

![The 808 bass page](../docs/screens/bass808.gif)

| Knob | Setting | What it does |
| --- | --- | --- |
| blue | **punch** | How far the pitch jumps up at the start of each note. 0 = no jump. |
| second | **punch time** | How quickly the pitch falls back to the note: from very fast (a click-like thump) to slow (an audible "pew" drop). |
| third | **decay** | How long the note takes to fade out by itself, from about 0.15 s to about 20 s. |
| red | **drive** | Distortion. 0 is clean; higher gets fatter and louder-sounding, up to heavy. |
| shift + blue | **tone** | Brightness after the distortion. Lower is darker and rounder. It follows the keyboard above the second C, so high notes don't go dull. |
| shift + second | **click** | A short tick at the start of each note, so the bass cuts through on small speakers. |
| shift + third | **sub** | Mixes in a second sine one octave lower, for a fuller, deeper bottom. |
| shift + red | **level** | Output level of the engine. 100 to begin with. |

Playing harder (higher velocity) gives a little more punch and a little more
drive, on top of the louder note the OP-1 already gives you.

Changed in version 2: two octaves lower, much louder (the first setting peaks at 0.91 of full scale instead of 0.41),
and it starts with more punch (55), drive (45) and click (35). A soft clip at the end keeps it from breaking up. A
sound saved with version 1 keeps its knobs, so turn its level up to 100.

### The two sounds it comes with

After the first restart with the pack installed, the OP-1 adds a folder
called `808 bass` to the sound browser, which shows up after the next restart.
(It only does this if there is room for both sounds plus 20 spare slots.)

- **long boom**: clean, deep, long tail. Polyphonic.
- **trap slide**: distorted, punchy, with a sub. It is set to legato play mode
  with glide, so overlapping notes slide into each other. Play one note, then
  press the next before letting go of the first to hear the slide.

To get slides on any sound: set the play mode to legato and turn up
portamento (glide) on the OP-1's play settings, then play overlapping notes.
This engine doesn't do the sliding itself; the OP-1 does it and the engine
follows the pitch.

### Tips

- The engine fades notes out by itself, so with a long decay setting, set the
  OP-1's release a little longer than you want the tail to be. A very long
  release keeps voices busy after you let go.
- If drive makes it too loud, lower **level** or the sound's volume.

## Building it

You need a copy of open-field with open-xy's pinned Blackfin compiler in it
(open-field's [build guide](https://github.com/LaP0573/open-field/blob/main/docs/build.md)),
plus Python 3 and Git Bash (or any bash). Then, from this repository's root:

```bash
bass808/build.sh <path to your open-field copy>
```

This writes `bass808/out/808 bass.pack`. open-field's tools only run from
inside an open-field folder, so the script copies open-field into a temporary
folder, puts this engine in it, builds there, and deletes the temporary copy.
Your open-field copy is not changed. The build is repeatable: the same sources
give the same file, byte for byte.

## Testing it on a computer

```bash
bass808/tests/run.sh <path to your open-field copy>
```

This builds the engine for the computer (with `g++ -m32` if you have it,
otherwise with Microsoft's Visual Studio Build Tools), plays notes through it
the same way the OP-1 calls it, and checks, across the keyboard (C1 to C6) and
seven different settings:

- silence before a note starts, sound after it starts
- the pitch matches the key (measured from the sound itself)
- the punch really starts the pitch high and lets it fall to the note, more
  with a higher punch setting and with harder playing
- nothing reaches full scale (no hard clipping) and there is no DC offset
- the engine's own fade reaches near silence (at least 60 dB down)
- heavy drive doesn't alias (no stray tones between the harmonics)
- a glide between two notes lands on the new pitch without a click, and a
  new note over a sounding one doesn't click

It also writes `bass808/out/demo.wav`: a short bass line, four bars of
**long boom** and four bars of **trap slide** with slides. For the demo, the
computer imitates the OP-1's own part (envelope, velocity loudness, glide), so
it is close to, but not exactly, what the unit will play.

## What has and hasn't been tested

Tested on a computer:

- The pack builds with open-field's own tools and pinned compiler, and the
  build is repeatable.
- The sound checks listed above all pass.

Not tested (needs an OP-1 Field):

- That the OP-1 loads the pack, lists the engine and plays it.
- How much processing time it really uses. The pack declares 32,000 cycles per
  voice. That number is an estimate read from the compiled code (about 25,000
  in the worst case, using open-field's `fold` example, which was measured on a
  unit, to calibrate), plus headroom. It has not been measured on the unit.
  open-field's notes say that having the OP-1's USB audio open on a computer
  adds a lot to the measured peak.
- That the two bundled sounds load (their settings, including legato and glide
  in **trap slide**, follow open-field's documented ranges, but haven't been
  loaded on a unit).
- How legato and glide feel on the unit, and whether a legato note sends the
  engine a "new note" signal. The engine handles both cases (a new note over a
  sounding one restarts the punch and fade without a click; a pitch change
  without a new note just follows the pitch).
- The T1 page drawing.

If you try it on an OP-1 Field, please note which of these worked.

## Files

| File | What it is |
| --- | --- |
| `bass808.cpp` | The engine: the sound (`bass808_render`) and the T1 page |
| `bass808_tables.h` | Number tables the engine reads (sine wave, knob curves), generated by `tools/make_tables.py` |
| `808 bass.pack` | The built pack, ready to copy to the unit |
| `bass808_card.s` | The pack's card, generated from `recipe.json` by open-field's tool during the build (don't edit) |
| `recipe.json` | Pack name, version, settings, declared cost, sounds |
| `long_boom.json`, `trap_slide.json` | The two bundled sounds |
| `build.sh` | Builds `808 bass.pack` |
| `tests/` | The computer test and demo writer |
| `tools/make_tables.py` | Regenerates `bass808_tables.h` |
| `tools/estimate_cycles.py` | Estimates the engine's processing cost from the compiled code |
| `NOTICE` | License |

MIT License; see `NOTICE`.
