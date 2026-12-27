# clawd 909 drums

A drum machine for the OP-1 Field, made as an [open-field](https://github.com/LaP0573/open-field) pack. It adds a new
choice called **`clawd 909 drums`** to the drum engine list. Pick it, and each of the 24 keys plays a different drum in the
style of a classic mid-80s drum machine: punchy kicks, snares, claps, toms, hats and cymbals.

Every sound is **made from scratch** by the pack while you play (oscillators, noise and filters). There are no
recordings or samples inside it, and nothing is copied from any other drum machine or from Teenage Engineering.

> **Status: not tried on a real OP-1 Field yet.** It builds, and a test on a computer checks the sound maths (see
> [What has been checked](#what-has-been-checked)). Whether it runs well on the device is still unknown.

## What you need

- An OP-1 Field running OS 1.7.3 with open-field installed (the open-field loader plus `base.pack`).
- `base.pack` from base 65 or later (the first base that keeps a drum engine's own values).
- `clawd 909 drums.pack` (in this folder) copied into the `packs` folder beside `base.pack`.

Copying files onto the OP-1 Field is something you do yourself, following open-field's
[guide](https://github.com/LaP0573/open-field/blob/main/docs/guide.md).

## How to use it

1. Go to drum mode on a drum sound that uses the **drum sampler** (any kit works).
2. Hold **shift** and press **T1** to open the drum engine list, and pick **`clawd 909 drums`**.
3. Play the keys. The kit underneath stays saved with the sound, but you won't hear it while `clawd 909 drums` is picked.

The sound's effect (T3), LFO (T4), level, sequencers and MIDI all work as they do with the drum sampler.

**The T1 page** shows the name of the last key you struck and four numbers for it: **pitch**, **decay**, **tone**
and **snap**. Above them Clawd is the DJ: kicks make the crowd
jump, snares, claps and toms flash the wall, and hats and cymbals fire the lasers.

![The clawd 909 drums page](../docs/screens/drums909.gif)

## The 24 keys

Key 1 is the leftmost key (F), key 24 the rightmost (E). The same drum sits on the same key on the original OP-1 and the OP-XY.

| Key | Note | Sound | What it is |
| --- | --- | --- | --- |
| 1 | F | kick | The main kick: a deep thump that starts at about 200 Hz and drops to about 50 Hz, with a click on top |
| 2 | F# | long kick | A longer, boomier kick |
| 3 | G | snare | Two tuned tones plus bright noise |
| 4 | G# | rim shot | A short, knocky rim shot |
| 5 | A | bright snare | More noise, longer rattle |
| 6 | A# | clap | Three quick bursts of noise and then a short tail, like several hands clapping |
| 7 | B | low tom | Low tom with a small pitch drop |
| 8 | C | closed hat | Short closed hi-hat. **Cuts off open hats** (keys 10 and 22) |
| 9 | C# | mid tom | Mid tom |
| 10 | D | open hat | Open hi-hat (stopped by keys 8 and 20) |
| 11 | D# | high tom | High tom |
| 12 | E | crash | Long crash cymbal |
| 13 | F | soft kick | A low kick with almost no click |
| 14 | F# | ride | Ride cymbal |
| 15 | G | low snare | Lower, fatter snare |
| 16 | G# | short rim | A shorter rim shot |
| 17 | A | ghost snare | A quiet, short snare for the notes in between |
| 18 | A# | short clap | A clap with a shorter tail |
| 19 | B | hard kick | A kick with a bigger click and sweep |
| 20 | C | pedal hat | Another closed hat. Also cuts off open hats |
| 21 | C# | floor tom | A tom under the low tom |
| 22 | D | long open hat | A longer open hat (stopped by keys 8 and 20) |
| 23 | D# | ride bell | The ride's bell: more ring, less hiss |
| 24 | E | short crash | Shorter crash |

The hats and cymbals are look-alikes. The original machine played recordings for these, so here they are built
from six buzzing, out-of-tune tones mixed with noise and filtered until they sound metallic.

## Shaping each key

With the page up:

| Knob | Turn | Shift + turn |
| --- | --- | --- |
| blue | pitch of the drum, up to two octaves each way (the drum sampler's own knob) | **kit**: one of the five |
| ochre | **decay** of the drum | **kit tune**, 12 semitones each way |
| grey | **tone** of the drum | |
| red | **snap** of its kind of drum (all kicks, all snares, all hats and so on) | |

The knobs set the drum you struck last, and the middle of each (50) is the designed sound. Tone is brightness, and on kicks how far
the pitch drops. Snap is the click of kicks and rims, the rattle of snares, the bursts of claps, the skin of toms and the
metal ring of hats and cymbals.

The five kits are classic, warehouse, tight, rave and dub. Choosing one sets every decay, tone and snap and the kit tune.
Everything is saved with the drum sound. Gain and pan are the drum sampler's own, per key.

The kits are also ordinary drum sounds, in [`presets/clawd 909 drums`](<../presets/clawd 909 drums>), so that you can find
them in the sound browser: in disk mode, copy the folder into the unit's `drum` folder. Each picks this engine by itself, and
without the pack it plays as a normal kit, from a recording of the same preset. A pack can't add drum sounds by itself.

Changed in version 2: version 1 took decay, tone and snap from the drum sampler's start, end and fade. Those are the slices of
the kit underneath, so many drums came out too short or too dull to notice. They are the engine's own values now
(open-field's "more values"), which need base 65. The drums also moved to new keys.

**Velocity is the accent.** Play harder (or with higher MIDI velocity) and the drum gets louder and brighter. With
velocity switched off, every hit gets the same strength (whatever the OP-1 Field sends then; if it sends none, the
hardest).

**Hat choke.** A closed hat (key 8 or 20) stops any open hat (key 10 or 22) on the same drum sound, like a real
hi-hat closing. This works no matter how the play mode is set.

**One-shot.** Every drum plays to its end even if you let go of the key. The play mode's choke group still works
(the drum sampler cuts a sound short and `clawd 909 drums` fades it out quickly).

## Without the pack

A sound saved with `clawd 909 drums` keeps its kit. Without this pack, or on an OP-1 Field without open-field, it simply
plays that kit. Put the pack back and `clawd 909 drums` returns.

## What has been checked

| Check | Result |
| --- | --- |
| Builds with open-field's own pack tool and its pinned compiler | Yes: `drums909.pack`, 21,712 bytes, SHA-256 `4c45d30d4644d6663e2ed8198e1a1ac43b07482f9f5379d1c8e0080aaaab4525` |
| Same file every build | Yes (rebuilt and compared) |
| Sound code follows the audio rules (no calls, no floating point, no division, small stack) | Yes; the build checks the compiled code makes no calls |
| Computer test: all 24 keys, soft and hard | 205 checks pass: every key makes sound, none clips at normal gain, every key fades to silence on its own (in about 2 s at most), harder hits are louder and brighter, the kick's pitch falls (about 160 Hz average in its first 12 ms, settling at about 52 Hz), closed hats cut open hats, tune and decay settings work, pan and gain work |
| On a real OP-1 Field | **Not tested.** Nothing has been run on the device |

**Processing cost.** The OP-1 Field asks each engine to say how much processing time it needs. Counting the compiled
code's instructions gave about 24,000 cycles per drum hit per block of sound (a cautious count). The pack declares
**36,000**, which leaves 50% extra for slowdowns the count can't see. The limit is 40,000. Only the device can
show the real number: open-field writes it to the device's log about every 17 seconds while the engine plays.

## Building it yourself

You need Python 3 and a copy of open-field with its compiler fetched (see open-field's
[docs/build.md](https://github.com/LaP0573/open-field/blob/main/docs/build.md)):

```bash
git clone https://github.com/LaP0573/open-field
cd open-field
git clone https://github.com/etcetc000/open-xy open-xy
python open-xy/sdk.py toolchain fetch
```

Then, from this `drums909` folder:

```bash
python -I build.py --open-field <path to open-field>
```

This copies open-field to a temporary folder (its tool only builds packs inside an open-field folder), adds this
pack there, builds it, and puts `drums909.pack` in `out/`. It also saves the compiled sound code's listing, which
the cycle count uses:

```bash
python -I tools/estimate_cycles.py
```

## Running the computer test

On Windows with Visual Studio Build Tools installed:

```bash
python -I test/run_test.py --open-field <path to open-field>
```

It prints each check and writes `out/demo_beat.wav`, a short beat played by the engine (two bars, played twice).

## Files

| File | What it is |
| --- | --- |
| `recipe.json` | The pack's description for open-field's tool: name, version, the engine, its cost and memory |
| `src/drums909.cpp` | The engine: the 24 drums, the five kits, the sound code and the T1 page |
| `../common/drumpanel.h` | The knobs, values and kits' layout, shared with 808 drums |
| `src/drums909_tables.h` | Two lookup tables (envelope speeds and filter settings), made by `tools/gen_tables.py` |
| `build.py` | Builds the pack (see above) |
| `tools/gen_tables.py` | Writes `src/drums909_tables.h` |
| `tools/estimate_cycles.py` | Estimates the processing cost from the compiled code |
| `test/host_test.cpp`, `test/run_test.py` | The computer test and the demo beat |
| `NOTICE` | Licence and credits |

`out/` holds build and test results and is not saved in git.
