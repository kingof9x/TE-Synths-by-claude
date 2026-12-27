# blot for the OP-1 Field

**blot** is an acid bass synth in the style of the Roland TB-303. A saw or square wave goes through a squelchy, resonant filter. Every note opens the filter, and the filter then closes again over a short time you choose. Loud notes ("accents") open it further and hit harder.

blot was written by pcppcp for the **original** OP-1 as part of [op1r](https://github.com/pcppcp/op1r). This folder brings it to the **OP-1 Field** as an [open-field](https://github.com/LaP0573/open-field) pack. A pack is a file you drop onto the unit; open-field loads it at start-up and adds blot to the Field's own list of synth engines, next to `fm`, `string` and the others.

> **Status: not tried on an OP-1 Field yet.** The pack builds, and on a computer its sound engine produces exactly the same samples as the original blot. Nobody has played it on a real unit yet, so treat it as a test version. See [What has and hasn't been tested](#what-has-and-hasnt-been-tested).

## What you need

- An OP-1 Field on OS 1.7.3 with open-field installed. open-field's [guide](https://github.com/LaP0573/open-field/blob/main/docs/guide.md) explains how to install it and where packs go.
- open-field's `base.pack` (the install page puts it on the unit for you).
- [`blot.pack`](blot.pack), in this folder (or build it yourself: see [Building it](#building-it)).

## Trying it

1. Put `blot.pack` in the unit's packs folder, next to `base.pack`, as open-field's guide describes. Then restart the unit.
2. Choose a synth sound. Hold **shift** and press **T1** to open the engine list, then pick **blot**. The list is in alphabetical order, so blot sits near the top.
3. Play. Press **T1** to see blot's page with its eight settings.
4. Restart once more and open the sound browser. A **blot** folder holds the two ready-made sounds, `acid` and `rubber`. They are only added if the unit has room for them plus 20 free sound slots.

If something goes wrong, hold the **help** key while switching on. That starts the unit without any packs (open-field's guide calls this "safe boot").

## The knobs

| Knob | Turn it | Hold shift and turn it |
| --- | --- | --- |
| Blue | **cutoff**: how bright the sound is, 30 Hz to 15 kHz | **wave**: saw (buzzy) to square (hollow) |
| Second | **reso**: the "squelch" (resonance) | **accent**: how much extra punch accented notes get |
| Third | **env mod**: how far each note opens the filter, 0 to 5 octaves | **drive**: overdrive, 1x to 3x |
| Red | **decay**: how fast the filter closes again, 40 to 640 ms | **level**: blot's output level |

blot's page (**T1**) shows all eight settings in plain units (Hz, %, ms). The top row is the knobs and the bottom row is the knobs with shift. If you point one of the unit's LFOs at a setting, its number moves as you play.

**Accent.** A note with velocity 100 or more (out of 127) counts as accented. It sweeps the filter further, closes it faster and plays louder. If your keyboard or sequencer sends every note at full velocity, every note will be accented. To switch accents off, turn **accent** (shift and the second knob) all the way down. To mix accented and normal notes, play from something that sends different velocities, such as a MIDI keyboard or sequencer.

**Slide.** Use the unit's own portamento. Set the play mode to mono or legato and give it a little glide time, on the envelope page (**T2**). The `acid` sound already does this.

The unit handles the volume envelope, velocity, glide, mono/legato, effects and LFOs for blot, the same as for any built-in engine.

### The two sounds

- **acid**: the classic squelchy 303 line. Low cutoff, high resonance, legato with a short slide.
- **rubber**: a rounder, louder square-wave bass with some drive.

## Sounds saved with blot

A sound you save with blot still opens with blot as long as the pack is installed. If you take the pack off, open-field plays the sound as silence and shows `'blot' is not on this unit`. Put the pack back and it plays again. On stock firmware without open-field, the sound plays with the built-in `dsynth` engine instead.

## What has and hasn't been tested

Tested on a Windows computer:

- **The pack builds** with open-field's own tools and its pinned Blackfin compiler. Building twice gives the same file byte for byte. open-field's own checker reads the built pack without complaint.
- **It sounds the same as the original.** A test program runs blot's sound engine on the computer next to op1r's original blot code. Over 3.6 million samples (8 settings, 10 pitches, 3 velocities, with a second legato note in each run), the two match exactly.
- **It plays notes without problems.** An acid pattern played with the default settings, both presets and everything turned up is never silent and never clips. All 6,561 combinations of each setting at minimum, middle and maximum, on low, middle and high notes, keep the filter in its safe range. With heavy drive plus accent the output reaches full level, which is the overdrive working as intended, just as in the original.
- **The filter numbers are correct for the Field.** The Field runs synth engines at 88,200 samples a second. The original OP-1's voices ran at that same rate, and re-calculating blot's filter tables for 88,200 Hz gives exactly the same tables.

Not tested:

- **Anything on an OP-1 Field.** It has not been played, loaded, or seen on a unit.
- **The fast oscillator code** (`blot_dsp.s`). This is the original's hand-written processor code. It runs only on the unit's chip, so the computer test uses the original's equivalent plain-C version instead. The two are meant to match, but only the unit can confirm it.
- **How much processing power it uses.** The pack tells open-field that one voice needs at most 36,000 processor cycles per block, out of the 40,000 allowed. That number is an estimate from reading the compiled code. It has not been measured. Once someone plays blot on a unit, open-field's log shows the real peak ("engine: 'blot' this period: ..."), and the number should be set from that measurement. Playing with a computer connected over USB audio adds to the load, so measure that way too.
- **Loudness next to the built-in engines.** The preset volumes were chosen on the computer so that `acid` and `rubber` come out about equally loud. They have not been compared with other sounds on the unit.
- **The page** (T1). How it looks has not been seen.

## Building it

You need Python 3, git, and a copy of open-field with its Blackfin compiler. Both are kept **outside** this repository:

```bash
git clone https://github.com/LaP0573/open-field ../open-field
git -C ../open-field clone https://github.com/etcetc000/open-xy open-xy
git -C ../open-field/open-xy checkout f10f6bd
python ../open-field/open-xy/sdk.py toolchain fetch
```

Then, from the root of this repository:

```bash
python -I blot/build.py --open-field ../open-field
```

This writes `blot/out/blot.pack`. The script builds in a temporary folder using open-field's tools from a fixed open-field version (release 0.50, commit `4c3f408`), and writes nothing into your open-field copy. After you change `recipe.json` or a preset, regenerate the pack's card file with `python -I blot/build.py --open-field ../open-field --card`.

This was built on Windows 11 with Git Bash and Python 3.14. `blot.pack` is 6,832 bytes, SHA-256 `e7db7fecef890eee969f2b71c911f6b8522022d7a285053a3a07a060a981f073`. The copy in this folder was built again on Linux with the same pinned toolchain and came out byte for byte the same.

## Running the computer test

The test needs a C++ compiler that can make 32-bit programs: Visual Studio Build Tools on Windows (found automatically), or `g++`/`clang++` with 32-bit support elsewhere. To compare against the original blot as well, also download op1r's source:

```bash
git clone https://github.com/pcppcp/op1r-src ../op1r-src
python -I blot/test/run_host_test.py --open-field ../open-field --op1r-src ../op1r-src
```

It prints one line per check and ends with `PASSED` or `FAILED`. It also writes `blot/test/out/blot_demo.wav`, a short acid pattern you can listen to. The fade-out at the end of each note in that file only imitates the unit's envelope.

## Files

| File | What it is |
| --- | --- |
| `recipe.json` | What the pack is: its name, version, source files, and the engine it adds (8 settings, 2 sounds, memory and processing needs) |
| `blot.cpp` | The engine: the sound code, which runs for each playing note, and the page on T1 |
| `blot_dsp.s` | The original's fast oscillator, in Blackfin processor code |
| `blot_tables.h`, `gen_tables.py` | The filter's tables, and the script that calculates them |
| `blot_card.s` | Generated by open-field's tools from `recipe.json` (do not edit by hand) |
| `acid.json`, `rubber.json` | The two sounds |
| `blot.pack` | The built pack to copy onto the unit (untested on hardware) |
| `build.py` | Builds `blot.pack` |
| `test/` | The computer test |
| `NOTICE`, `LICENSE` | Credits and license |

## Credits and license

blot is by **pcppcp** ([op1r](https://github.com/pcppcp/op1r)). op1r credits **Serhii Tonkoshkuryk** for the 303 filter port. The filter follows **Robin Schmidt's** [Open303](https://github.com/RobinSchmidt/Open303) (MIT license). The pack runs on **open-field** (MIT license).

This folder is free software under the **GNU GPL, version 3 or later** (`LICENSE`). `NOTICE` lists every copyright notice and the original licenses. The folder contains no firmware and no Teenage Engineering assets.
