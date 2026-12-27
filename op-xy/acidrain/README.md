# Acid Rain

> **Changed from the original.** This copy of Acid Rain (from [frankoooooooo/acid-rain](https://github.com/frankoooooooo/acid-rain)
> at `bffa5ea`) has a new screen, Clawd in the rain under an acid smiley umbrella, is louder, and has a new second page:
> wave, sub, pH and drive. The original's accent, slide and dew controls, and the rain that dealt accents, slides and
> octaves by chance, are gone: accents and slides are left to the notes. The hardware CPU record in REPORT.md was measured
> with the original. See [../README.md](../README.md).

A TB-303 voice for the OP-XY, an [Open-XY](https://github.com/etcetc000/open-xy)
machine (ID `acidrain`). The sound is Robin Schmidt's
[Open303](https://github.com/RobinSchmidt/Open303) in fixed point.

## Controls

Press any encoder to switch pages.

| Page | Control | Default | What it does |
| --- | --- | --- | --- |
| 1 | cutoff | 40 | The filter's cutoff, 220 Hz to 5.6 kHz. On screen: how far apart the rings on the water are |
| 1 | reso | 40 | Resonance. On screen: how many rings a note makes |
| 1 | env mod | 50 | How far the filter envelope opens the cutoff. On screen: the rain's slant |
| 1 | decay | `0.4s` | The filter envelope's decay, 0.2 to 2 s. On screen: how long the rings last |
| 2 | wave | 0 | From saw to square |
| 2 | sub | 0 | Mixes in an oscillator an octave under the note |
| 2 | ph | `7.0` | Turn anticlockwise for acid: corrosion (wavefold and grit). 7.0 is clean |
| 2 | drive | 25 | Drive into a soft clip. On screen: how hard it rains, with lightning on every fourth note past half |

- **Accents and slides come from the track.** The OP-XY doesn't tell an engine how hard a note was played or that notes
  overlap, so here they are the OP-XY's own: a hard note is louder (velocity sensitivity) and a note that starts while
  the last is held glides (legato with portamento) and lets the filter envelope run on. The presets are set up that way.
  On a sound of your own, set these on the track's play settings. The amounts in the presets were chosen without a
  unit, so tune them by ear. The filter does not open further on an accent, as it does on the OP-1 Field.
- [Acid Seq](../acidseq) plays accents as loud notes and slides as overlapping ones.
- **Body**: as resonance rises, the band under 150 Hz is added back (up to
  +4 dB at full resonance), so the squelch doesn't thin the bass.

Env mod and decay are an envelope on the engine page, which the OP-XY's UX
guide normally leaves to the track's own envelopes. They stay because the 303's
filter envelope, and how accent plays against it, are the voice's own
character, not a general-purpose envelope.

**Defaults are clean**: a saw, no sub, no corrosion and a little drive. Leave the track's own filter fully open, as the
presets do, and use legato play mode.

### Limits

- The voices share one note clock across every track that plays Acid Rain, so play it on one track at a time.

## Presets

`drizzle`, `bubble`, `glide`, `storm` and `sub drip`, the same five as on the OP-1 Field and the original OP-1, and the
original machine's `squelch`, `shower`, `downpour`, `corroded`, `glider` and `monsoon`. They live in `presets/` (written from
`definition.json` by `tools/make_presets.py`). They and the generated init
preset (`presetDefaults` in `machine.json`) use a short amp release (1024), so
notes stay plucky.

## Develop

Keep the [SDK](https://github.com/etcetc000/open-xy) beside this repository as
`../open-xy`, on `staging`.

```sh
python ../open-xy/sdk.py test --machine .
python ../open-xy/sdk.py preview --machine . --out ../previews/acidrain-001
python ../open-xy/tools/serve_harness.py --preview ../previews/acidrain-001
```

The tables and artwork are generated; edit the scripts and run them again:

- `tools/make_tables.py` writes `tables.h`.
- `tools/make_panel.py` writes `panel.svg.fragment` and `display_tables.h`.
- `tools/make_presets.py` writes `presets/`.

`tests/sound.cpp` checks the headroom at every corner (with stacked accents and
the lowest notes), accents and slides as the OP-1 Field asks for them, wave, sub, drive and silence.
`tests/display.cpp` checks that every frame is valid, that the screen is still
at rest and that the redraw stays near 20 nodes a frame. [REPORT.md](REPORT.md)
has the measurements.

## Licence

MIT (see [LICENSE](LICENSE)). The DSP is derived from Open303, Copyright (c)
2009 Robin Schmidt, under the MIT License; its notice is in [NOTICE](NOTICE).
