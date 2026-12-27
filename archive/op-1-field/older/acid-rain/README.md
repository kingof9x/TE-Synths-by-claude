# acid rain: an OP-1 Field synth engine (open-field pack)

`acid rain.pack` adds a TB-303-style synth engine called **acid rain** to the OP-1 Field's engine list. It is a port of
[acid-rain](https://github.com/frankoooooooo/acid-rain) (an OP-XY machine, MIT), which is Robin Schmidt's
[Open303](https://github.com/RobinSchmidt/Open303) (MIT) in fixed point. It needs
[open-field](https://github.com/LaP0573/open-field) (OS 1.7.3) with its `base.pack`.

> **Not tried on an OP-1 Field yet.** It builds, and it passes tests on a computer. Nobody has played it on the unit.
> See [What was tested](#what-was-tested).

## Install

1. Install open-field on your OP-1 Field first, from [the install page](https://lap0573.github.io/open-field/), if you haven't already.
2. Download [`acid rain.pack`](acid%20rain.pack) from this folder.
3. Add it to the unit, either way:
   - **Install page:** boot normally, connect USB, open [the install page](https://lap0573.github.io/open-field/), click **connect**,
     click **+** and pick `acid rain.pack`, then send. Press **T1** on the OP-1 to confirm.
   - **By hand (Windows or Linux):** enter disk mode, open the `packs` folder (the one holding `base.pack`), copy
     `acid rain.pack` next to `base.pack`, leave disk mode and restart.
4. To remove it, delete `acid rain.pack` from `packs` (or untick it on the install page) and restart. Hold **help**
   while powering on to start without any packs if something goes wrong.

## Play it

On a synth sound, hold **shift** and press **T1**, then pick `acid rain` from the engine list (it is sorted by name,
so it comes first, before `amp`). Press **T1** to see its page.

| Knob | Without shift | With shift |
| --- | --- | --- |
| Blue | **cutoff**, 0 to 1000: 220 Hz to 5.6 kHz (shown in Hz) | **accent**: 0 off, 1 on, 2 auto |
| Second | **reso**, 0 to 100 | **slide**: 0 off, 1 on, 2 auto |
| Third | **env mod**, 0 to 100 | **ph**, 20 to 70: pH 2.0 to 7.0 (7.0 is clean) |
| Red | **decay**, 0 to 100: 0.2 s to 2.0 s | **dew**, 0 to 100: how often it "rains" accents (0 never) |

- **Accent**: *on* accents every note. *auto* accents notes played hard (velocity 100 and up) and the notes the "rain"
  picks (when dew is above 0). An accent is louder, with a shorter, brighter filter sweep that builds up over
  consecutive accents, as on a 303.
- **Slide**: *on* glides every note in from the previous one (about 60 ms) without restarting the filter envelope.
  *auto* slides legato notes (a key pressed while another is still held) and the notes the "drizzle" picks (more as
  pH goes down). The OP-1's own play mode and portamento work too: use **legato** play mode for 303-style lines.
- **pH** under 7 adds corrosion (a gritty fold that deepens over consecutive accents), more auto slides and octave jumps.
- The OP-1 applies its own amp envelope, velocity, glide, play mode, effects and LFOs on top, as for any engine.

It comes with two sounds, **squelch** and **drizzle** (acid-rain's presets of those names, legato play mode). After
the first start with the pack, restart once more and they appear in an `acid rain` folder in the sound browser, if
the unit has room for them plus 20 more sounds.

Defaults: cutoff 400 (about 800 Hz), reso 40, env mod 50, decay 30 (0.4 s), accent auto, slide off, pH 7.0, dew 0.

## How the port works

- `engine.h` is acid-rain's `engine.cpp` with as few changes as possible (each is listed at its top). `core.h`,
  `rain.h`, `tables.h` and `rain_tables.h` are acid-rain's, unchanged apart from one `#include`.
- acid-rain renders 64 samples at 44.1 kHz per block. The OP-1 Field engine renders 128 samples at 88.2 kHz per block:
  the same 1.45 ms. So the voice still runs at 44.1 kHz, every table keeps its meaning (no table had to be
  regenerated), and `acid_rain.cpp` doubles each block to 88.2 kHz with a cheap 4-point interpolator. This halves the
  filter's work, for the OP-1's per-voice cycle budget.
- The OP-1 gives one pitch per block (glide and bend included) instead of one per sample, and no per-step accent or
  slide, so velocity and legato fill those roles on *auto*.
- The audio code uses no division, no floating point and no 64-bit multiply on the unit: the 32-bit fractional
  multiply is one Blackfin+ instruction (the same instruction acid-rain uses on the OP-XY; the OP-1 Field's BF703 has
  the same instruction set), and the one divide per block is done with shifts.
- `recipe.json` declares **30,000 cycles** per voice (the limit is 40,000) and 512 bytes of memory per voice. The
  30,000 is an estimate from counting the compiled instructions (roughly 11,000 to 12,000 per block), **not a
  measurement**. If the unit logs peaks above it, the number in `recipe.json` must go up.

## Build it yourself

You need Python 3, a clone of [open-field](https://github.com/LaP0573/open-field) with open-xy and its Blackfin
toolchain inside it (open-field's `docs/build.md`), then:

```bash
pack/build.sh <path to open-field>
```

`build.sh` copies this folder into the open-field checkout as `acid-rain/` (open-field's tools read sources from its
root), writes `acid_rain_card.s` from `recipe.json` and runs:

```bash
python -I tools/pack_build.py build3 --recipe acid-rain/recipe.json --profile profiles/op1f-1.7.3.json --out "acid rain.pack"
```

**About the toolchain used here.** open-xy's `toolchain fetch` has no ready-made download for Linux, so the compiler
was built from the pinned source (deanm1278/blackfin-plus-gnu at `e4408a15`) with open-xy's own
`tools/gcc/build-linux.sh`, without its Debian version checks. To check that this home-built compiler is
trustworthy, it was used to build open-field's own `examples/pluck`: the result was byte-for-byte identical to the
released `pluck.pack` (same SHA-256 as open-field's `packs/built.json`). The `acid rain.pack` in this folder has
SHA-256 `c7e3f74c99215de770de3e4e3b1010b040bcb5b5d721af943b037ddb6151a981` (10,136 bytes); building again gives the
same file.

## Tests (on a computer)

```bash
pack/tests/run.sh <path to open-field> <path to acid-rain> <path to open-xy>
```

1. `tests/host_test.cpp` compiles `acid_rain.cpp` for a computer (32-bit, as open-field's host tests do) and calls
   `acid_rain_render` the way the base would. It checks: silence before a note begins; a note sounds; no clipping at
   any of the 256 corners of the eight values with stacked hard notes from MIDI note 0 to 127 (loudest peak 0.625 of
   full scale); every sample of every block is written; slides sound; a held note decays to silence; the page's text
   (`5.6k`, `0.40s`, `auto`, `5.5`, `220hz`). It writes `tests/out/line.wav` to listen to.
2. `tests/compare/` builds acid-rain's original `engine.cpp` (with Open-XY's SDK headers) next to this port's
   `engine.h` and feeds both the same notes and settings: 2,400 blocks, **0 differences** (against acid-rain v1.0.2, `39be753`). So the voice before the
   upsampler is acid-rain's sound, bit for bit (on a computer).

## What was tested

| What | Status |
| --- | --- |
| Pack builds with open-field's `pack_build.py build3` (compile, link, proof) | ✅ Built: `acid rain.pack`, 10,136 bytes |
| No division, memset or other runtime routine linked; only base helpers named (the same ones `pluck` uses) | ✅ Checked in the compiled object |
| open-field's format check (`publish_check.py --forms-only`) | ✅ Passed |
| Host test: sound, no clipping, silence before a note, decay, page text | ✅ Passed on a computer |
| Port matches acid-rain's original DSP | ✅ Bit-identical on a computer (2,400 blocks) |
| CPU cost on the unit (must stay under the declared 30,000 cycles per voice) | ❌ **Not tested.** Estimated only |
| Sound on the OP-1 Field | ❌ **Not tested** |
| Engine appears in the list, page on T1, knobs, LFOs, presets folder | ❌ **Not tested** |
| Velocity accent and legato slide on the unit (depend on how the firmware sends notes in legato mode) | ❌ **Not tested** |

## Files

| File | What it is |
| --- | --- |
| `acid rain.pack` | The built pack to copy onto the OP-1 |
| `acid_rain.cpp` | OP-1 side: render callback, upsampler, the T1 page |
| `engine.h` | acid-rain's voice (from `engine.cpp`), lightly adapted |
| `core.h`, `rain.h`, `tables.h`, `rain_tables.h` | acid-rain's state, rain model and tables, unchanged |
| `q31.h` | The Q31 multiply from Open-XY's SDK |
| `recipe.json` | open-field recipe: name, eight values, cycles, memory, presets |
| `acid_rain_card.s` | Generated from `recipe.json` by `pack_build.py card` (do not edit) |
| `squelch.json`, `drizzle.json` | The two bundled sounds |
| `build.sh`, `tests/` | Build and test scripts |
| `NOTICE` | MIT notices of acid-rain, Open303, Open-XY and open-field |
