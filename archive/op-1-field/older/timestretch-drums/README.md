# timestretch for the OP-1 Field

A drum engine for [open-field](https://github.com/LaP0573/open-field) on the OP-1 Field (OS 1.7.3) that plays a drum kit's sample in time with your tempo. Each of the 24 drum keys plays its own slice of the sample, in one of two ways:

- **repitch**: the slice speeds up or slows down like a record, so its pitch moves with its speed.
- **timestretch**: the slice's length follows the tempo while its pitch stays where you set it.

You choose how long a slice lasts: **free** (its own speed), or **1/4, 1/2, 1, 2, 4 or 8 bars** at the OP-1 Field's current tempo.

It is a port of the OP-XY "Timestretch" sample engine from [open-xy-core-machines](https://github.com/etcetc000/open-xy-core-machines) (`machines/timestretch`). The ideas and controls come from there. The code that makes the sound is new (see [About the license](#about-the-license)).

> **Status: built, not tested on an OP-1 Field.** The `.pack` file below was built on a computer, and the sound code passed tests on a computer. Nobody has run it on a device yet. A computer build doesn't prove it works on the hardware. Read [Trying it on your OP-1 Field](#trying-it-on-your-op-1-field) before you copy it over.

## Which open-field route, and why

open-field gives a pack two ways to make sound from a sample. This pack uses **a drum engine that sounds** (open-field base 63, `docs/drum-engine.md`).

| | Drum engine that sounds (chosen) | Synth engine playing its sound's sample |
| --- | --- | --- |
| Per-key slices | **Built in.** The drum sampler already has 24 keys, each with its own start, end, pitch, play mode (loop or once), direction (reverse), pan and gain. The engine receives the struck key's settings on every block. | None. A synth sound has one sample and one set of eight knobs. Per-key slices would need a slicing system and page of our own. |
| Editing slices | The drum sampler's own knobs and keys keep working on its page. | All controls would have to be built. |
| Getting audio in | The kit you already load, or the drum sampler's Drop. | A Drop key handled by our page, with a fade-out and a drop request (`docs/sample.md`). |
| Matches the original | Yes. The OP-XY Timestretch is a fork of the OP-XY drum sampler, with per-pad samples and settings. | No. |
| Extra settings (mode, length) | Two "more values" (base 65): saved with the sound, reachable by the LFO. | Two of the eight knob values. |
| Voices | 8 | 6 |

The drum route fits because the original is a drum-sampler fork: what it adds per pad (start, end, loop/once, reverse, pitch, volume) is already there on the OP-1 Field's drum sampler. The pack only adds what the stock sampler doesn't have: the two playback modes and tempo sync.

## How to use it

Needs open-field's base **65 or later** (the current base is 76, release 0.50).

1. Load a drum kit on a drum sound, as usual (the drum sampler, not `dbox`).
2. Hold **shift** and press **T1**, and pick `timestretch` from the drum engine list. The kit stays loaded. Its sample and slice points are still there.
3. Press **T1**. The engine's page shows two settings:
   - **Click the blue knob** to switch **repitch / stretch**.
   - **Click the red knob** to step the **length**: free, 1/4 bar, 1/2 bar, 1 bar, 2 bars, 4 bars, 8 bars, then free again.
4. Turn the knobs as usual. They go to the drum sampler and change the struck key's start, end, pitch, play mode, direction, pan and gain, just as before.
5. Play keys. A key set to **loop** repeats its slice in time with the tempo until you let go. A key set to **one shot** plays it once over the chosen length. A key set to **gate** plays until you let go.

The mode and length are the same for all 24 keys of a sound and are saved with the sound. They start at **repitch, free**, so picking the engine sounds like the kit until you change them. Saved without the pack (or on a stock OP-1 Field), the sound simply plays its kit as before.

## What works and what was left out

| Feature of the OP-XY original | Here | Why |
| --- | --- | --- |
| Repitch and timestretch modes | **Yes** | |
| Sync to 1/4, 1/2, 1, 2, 4, 8 bars, following the tempo | **Yes** | Uses `period`, the tempo the unit hands the engine every block |
| Start, end per key | **Yes** | The drum sampler's own per-key start and end |
| Loop or play once per key | **Yes** | The drum sampler's own per-key play mode |
| Reverse per key | **Yes** | The drum sampler's own per-key direction |
| Pitch per key | **Yes** | The drum sampler's own per-key pitch, plus the octave |
| Volume | **Yes**, as the key's gain and the note's velocity, plus pan | The engine has to apply these itself. Gain is held at "unity" above the knob's middle, so nothing can clip |
| Mode and length per pad | **No: per sound** (all 24 keys share them) | Kept small. 48 more values could do it, but no knob reaches them without a bigger page |
| Source BPM instead of a bar length | **No** | Needs a BPM entry page. Bar length covers the common case |
| BPM read from the file name | **No** | open-field hands an engine the sample's audio, not its file name |
| Suggested length from duration | **No** | Needs the slice's true length, but the drum sampler stores slices as fractions of the whole sample memory |
| Slice, copy, paste pads, edit several pads | **No** | The drum sampler's own tools do some of this. The rest needs pages of our own |
| The fade knob (attack/release) | **No** | A short fixed fade (3 ms in, 3 ms out) avoids clicks instead |
| Choke group | **Yes** | The unit cuts the voice. The engine fades it out in about 0.4 ms |

## How it works (in plain terms)

- **Repitch** reads the slice faster or slower. To make a slice last, say, 2 bars, the engine works out how fast to read it from the slice's length and the tempo, every time either changes.
- **Timestretch** keeps a "tempo cursor" that walks through the slice at that same speed. Two short overlapping snippets ("grains", 46 ms each) play the audio around the cursor at the key's own pitch. One fades in while the other fades out, so the sound never stops. When a grain restarts, the engine looks up to about 2 ms either side for the spot where the waveform best continues the one already playing. This removes most of the warble that simple grain players have. The two fades always add up to exactly 100 %, so the output is never louder than the sample.
- Everything is whole-number arithmetic. The OP-1 Field's audio thread rules forbid floating point, 64-bit multiplies, division and calls to other code, and the build checks that the compiled audio code calls nothing.

## About the license

The OP-XY Timestretch was described as MIT. **It isn't, quite.** In open-xy-core-machines, the source files in `machines/timestretch` are marked `AGPL-3.0-only`, and its core stretch code (`analysis.h`, `stretch.h`) adapts Capicola, which is AGPL. Only the rest of that repository is MIT. Copying or converting that code would put this folder, and the `.pack` built from it, under the AGPL. That decision belongs to you, not to a port.

So nothing was copied. The sound code here (`ts_dsp.h`) was written from scratch using a well-known textbook method, and this folder is MIT. Also, the OP-XY version was already fixed-point (it had no float to convert). Only the untouched Capicola reference files use float. [NOTICE](NOTICE) has the details and keeps the MIT notices.

If you'd rather have a faithful port of the Capicola-based stretch (its keyframe analysis may sound better on some material), that is possible. It would make this folder and the pack AGPL-3.0, and it would need an analysis pass outside the audio thread.

## What is tested

**On a computer** (`tests/stretch_test.cpp`, which runs the exact sound code the pack runs), all 29 checks pass:

| Check | Result |
| --- | --- |
| 2-second, 441 Hz sine stretched to 0.5x (1/2 bar at 120 BPM): length | 88,448 output frames, expected 88,197 (+0.3 %, the 3 ms fade-out and block rounding) |
| Same at 2x (2 bars): length | 353,024, expected 352,788 (+0.07 %) |
| Pitch held in timestretch at 0.5x and 2x | 441.36 Hz and 441.33 Hz (source 441 Hz) |
| Pitch moves in repitch at 0.5x and 2x | 882.05 Hz and 220.51 Hz (expected 882 and 220.5) |
| 97 BPM, 1 bar, timestretch | length within 0.07 %, pitch 441.34 Hz |
| Key pitch +12 in timestretch | length kept, pitch 882.41 Hz |
| Stereo and reverse | length right, left/right kept apart |
| No clipping: sine at 90 %, a full-scale click train and a full-scale sine sweep, both modes, 0.5x and 2x | the loudest output never exceeds the source's loudest sample |
| Loop on the tempo grid, 8 loops of 1/2 bar | repitch: exactly on the grid. Timestretch: within 1,008 output frames (11 ms) |
| Gate: let go after 20,000 frames | the voice ends within one block (128 frames) of the 3 ms fade |

**The build** (`build.py`) compiled the pack with open-xy's pinned Blackfin toolchain on Windows. open-field's own pack check passed. The compiled audio function makes no calls at all (no division, 64-bit or float helpers), and its stack use is about 150 bytes (the limit is 1 KiB). Building twice gives the same file. The same setup rebuilt open-field's own `thump` example byte for byte, matching open-field's recorded SHA-256.

`timestretch.pack`: 6,056 bytes, SHA-256 `f301f0162352f70d609e61cab503db5071d450178fd136da226f468906d3e548`, built against open-field commit `4c3f408` with open-xy at `f10f6bd` (rebuilt 2026-12-24 from the sources in this folder: the earlier 6,052-byte pack did not match them).

## What is not tested

Nothing has run on an OP-1 Field. In particular, these are unknown:

- Whether the engine appears in the list, sounds, and survives a save and reload.
- **CPU cost.** The recipe declares 32,000 cycles per voice per block as a guess, not a measurement. Eight voices of timestretch at once is the heaviest case. If the unit runs out of time, the base switches the engine off until the next restart (the page shows "switched off"). Measure the peak from the base's log line `drum voices: 'timestretch' this period: ...` with a computer's USB audio open, as open-field advises, and adjust `cycles`.
- **Speed assumptions.** The engine assumes the kit's sample is 44.1 kHz and that the unit's `step` of 2^27 means "own speed" (as open-field's header says). If the sample plays an octave off on the device, this is where to look.
- **Slice positions.** open-field says the key's start and end are fractions of the sample memory (`room`). If slices land in the wrong place on the device, this assumption is wrong.
- Whether the knob clicks (blue and red) reach the page as expected, and whether the drum sampler's knobs still edit keys while this page is up.
- The gain and pan mapping against the stock drum sampler's loudness.

## Trying it on your OP-1 Field

Do this yourself. The pack is untested, so expect possible silence, a "switched off" page, or the pack being skipped. open-field's base disables an engine that misbehaves rather than crashing, but untested code always carries some risk. Keep your stock firmware backup.

1. Make sure open-field's base is 65 or later.
2. Put the OP-1 Field in disk mode, copy `timestretch.pack` into the `packs/` folder, leave disk mode and restart.
3. Follow [How to use it](#how-to-use-it). To remove it, delete `timestretch.pack` from `packs/` in disk mode and restart.

Please report what happened: whether it appeared, how it sounded, and the base's log lines that mention `timestretch`.

## Building it yourself

You need Python 3 and an open-field checkout with its toolchain (open-field `docs/build.md`):

```bash
git clone https://github.com/LaP0573/open-field
cd open-field
git clone https://github.com/etcetc000/open-xy open-xy
python open-xy/sdk.py toolchain fetch
```

Then, from this repository's root:

```bash
python -I timestretch/build.py --open-field <path to open-field>
```

This writes `timestretch/timestretch.pack` and `timestretch/timestretch_card.s`. It copies the sources into `<open-field>/timestretch/` for the build, because open-field's tools build only inside their own tree. That copy is scratch: don't commit it to open-field.

## Running the computer test

With any C++ compiler:

```bash
g++ -O2 -std=c++11 -o stretch_test timestretch/tests/stretch_test.cpp && ./stretch_test
```

On Windows with Visual Studio's Build Tools, from a "Developer Command Prompt":

```bat
cl /O2 /EHsc timestretch\tests\stretch_test.cpp && stretch_test.exe
```

It prints one line per check and `ALL PASSED` at the end.

## Files

| File | What it is |
| --- | --- |
| `ts_dsp.h` | The sound code: repitch, timestretch, sync, loop/once, reverse. No open-field names, so the test can run it |
| `timestretch.cpp` | The open-field glue: the audio callback, reading the kit's sample, the page, the knob clicks |
| `recipe.json` | What the pack asks of open-field (a drum engine that sounds, 2 more values, 128 bytes a voice) |
| `timestretch_card.s` | Generated from `recipe.json` by open-field's tools. Don't edit it by hand |
| `build.py` | The build (see above) |
| `tests/stretch_test.cpp` | The computer test |
| `timestretch.pack` | The built pack (untested on hardware) |
| `NOTICE` | Licenses and credits |
