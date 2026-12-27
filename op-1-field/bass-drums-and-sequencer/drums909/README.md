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
- `base.pack` from base 63 or later (the first base that lets a drum engine make its own sound).
- `clawd 909 drums.pack` (in this folder) copied into the `packs` folder beside `base.pack`.

Copying files onto the OP-1 Field is something you do yourself, following open-field's
[guide](https://github.com/LaP0573/open-field/blob/main/docs/guide.md).

## How to use it

1. Go to drum mode on a drum sound that uses the **drum sampler** (any kit works).
2. Hold **shift** and press **T1** to open the drum engine list, and pick **`clawd 909 drums`**.
3. Play the keys. The kit underneath stays saved with the sound, but you won't hear it while `clawd 909 drums` is picked.

The sound's effect (T3), LFO (T4), level, sequencers and MIDI all work as they do with the drum sampler.

**The T1 page** shows the name of the last key you struck and four numbers for that key: **tune**, **decay**, **tone**
and **snap**. The numbers follow the knobs while that key is sounding. Above them Clawd is the DJ: kicks make the crowd
jump, snares, claps and toms flash the wall, and hats and cymbals fire the lasers.

![The clawd 909 drums page](../docs/screens/drums909.gif)

## The 24 keys

Keys are counted from the lowest (0) to the highest (23).

| Key | Sound | What it is |
| --- | --- | --- |
| 0 | kick | The main kick: a deep thump that starts at about 200 Hz and drops to about 50 Hz, with a click on top |
| 1 | kick short | A tighter, shorter kick |
| 2 | kick long | A longer, boomier kick |
| 3 | kick hard | A kick with a bigger click and sweep, always at its brightest |
| 4 | snare | Two tuned tones plus bright noise ("snappy") |
| 5 | snare snappy | More noise, longer rattle |
| 6 | snare tight | Higher and shorter |
| 7 | rim | A short, knocky rim shot |
| 8 | clap | Three quick bursts of noise and then a short tail, like several hands clapping |
| 9 | clap big | Wider bursts and a longer tail |
| 10 | tom low | Low tom with a small pitch drop |
| 11 | tom mid | Mid tom |
| 12 | tom high | High tom |
| 13 | hat closed | Short closed hi-hat. **Cuts off open hats** (keys 15 and 16) |
| 14 | hat pedal | Even shorter closed hat. Also cuts off open hats |
| 15 | hat open | Open hi-hat (stopped by keys 13 and 14) |
| 16 | hat half | Half-open hat (stopped by keys 13 and 14) |
| 17 | crash | Long crash cymbal |
| 18 | crash short | Shorter crash |
| 19 | ride | Ride cymbal |
| 20 | ride bell | The ride's bell: more ring, less hiss |
| 21 | tom floor | A tom lower than the low tom |
| 22 | kick sub | A very low, long kick with almost no click |
| 23 | snare accent | A snare that's always at its brightest |

The hats and cymbals are look-alikes. The original machine played recordings for these, so here they are built
from six buzzing, out-of-tune tones mixed with noise and filtered until they sound metallic.

## Shaping each key

Each key keeps its own drum sampler settings. `clawd 909 drums` uses those same settings for something new:

| Drum sampler setting | In `clawd 909 drums` | What it changes |
| --- | --- | --- |
| pitch | **tune** | Higher or lower, up to 2 octaves each way. On claps, hats and cymbals it also moves the brightness |
| start | **decay** | How long the drum rings: from about a quarter of the normal length up to about four times as long |
| end | **tone** | Kicks: how far the pitch drops. Snares, rim, clap, toms, hats, cymbals: how bright the noise is |
| fade | **snap** | Kicks and rim: the click. Snares: the rattle. Clap: the bursts. Toms: the skin noise. Hats and cymbals: the metal ring |
| gain | gain | Volume of that key (the middle is normal; all the way up is twice as loud) |
| pan | pan | Left or right |

**The middle of each setting gives the designed sound.** On the T1 page, decay, tone and snap read 50 at the middle.

Good to know: start and end come from the kit's slice points, so each key may begin with a different decay and tone
depending on the kit underneath. If a drum sounds very short, very long, dull or harsh, turn that key's decay or tone
toward the middle (50 on the T1 page).

**Velocity is the accent.** Play harder (or with higher MIDI velocity) and the drum gets louder and brighter. With
velocity switched off, every hit gets the same strength (whatever the OP-1 Field sends then; if it sends none, the
hardest).

**Hat choke.** A closed hat (key 13 or 14) stops any open hat (key 15 or 16) on the same drum sound, like a real
hi-hat closing. This works no matter how the play mode is set.

**One-shot.** Every drum plays to its end even if you let go of the key. The play mode's choke group still works
(the drum sampler cuts a sound short and `clawd 909 drums` fades it out quickly).

## Without the pack

A sound saved with `clawd 909 drums` keeps its kit. Without this pack, or on an OP-1 Field without open-field, it simply
plays that kit. Put the pack back and `clawd 909 drums` returns.

## What has been checked

| Check | Result |
| --- | --- |
| Builds with open-field's own pack tool and its pinned compiler | Yes: `drums909.pack`, 15,688 bytes |
| Same file every build | Yes (rebuilt and compared) |
| Sound code follows the audio rules (no calls, no floating point, no division, small stack) | Yes; the build checks the compiled code makes no calls |
| Computer test: all 24 keys, soft and hard | 193 checks pass: every key makes sound, none clips at normal gain, every key fades to silence on its own (longest: crash, about 2.2 s), harder hits are louder and brighter, the kick's pitch falls (about 160 Hz average in its first 12 ms, settling at about 52 Hz), closed hats cut open hats, tune and decay settings work, pan and gain work |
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
| `src/drums909.cpp` | The engine: the 24 drums, the sound code and the T1 page |
| `src/drums909_tables.h` | Two lookup tables (envelope speeds and filter settings), made by `tools/gen_tables.py` |
| `build.py` | Builds the pack (see above) |
| `tools/gen_tables.py` | Writes `src/drums909_tables.h` |
| `tools/estimate_cycles.py` | Estimates the processing cost from the compiled code |
| `test/host_test.cpp`, `test/run_test.py` | The computer test and the demo beat |
| `NOTICE` | Licence and credits |

`out/` holds build and test results and is not saved in git.
