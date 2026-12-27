# 808 Bass

A sine bass in the manner of a long 808 kick played as a note, for custom OP-XY firmware built with the
[Open-XY SDK](https://github.com/etcetc000/open-xy). The pitch starts above the note and drops onto it, the level
decays like a drum, and a soft clip and a filter shape the tone. Up to eight notes at once. It plays two octaves under the keys, so the whole
keyboard is bass.

Ported from our 808 bass for the OP-1 ([plugins/bass808](../../op-1/plugins/bass808)): the same sound code, at the
OP-XY's sample rate.

| Encoder | Page 1 | Page 2 (press any encoder) |
| --- | --- | --- |
| 1 | **punch**: how far above the note the pitch starts, up to two octaves | **tone**: dark to open |
| 2 | **time ms**: how long the pitch takes to drop, 6 to 120 ms | **click**: a burst of noise at the start |
| 3 | **decay**: 0.15 to 20 s to silence | **sub**: a sine an octave down |
| 4 | **drive**: 1.5x to 10x into a soft clip | **hold**: the level a held note settles at, instead of dying away |

The track's own envelope comes after the engine. The init sound gives it a long release so a short key press
lets the note ring out; shorten the release on M2 to cut notes at key up. Slides are the OP-XY's own portamento.

## The screen

Clawd, in headphones, stands on a speaker lying on the floor. Each note makes Clawd jump and sends waves out
across the floor.

| Control | What it changes on the screen |
| --- | --- |
| punch | How high Clawd jumps |
| time | How long the jump takes |
| decay | How far the waves travel |
| drive | How heavy and bright the waves are |
| tone | How many waves a note sends, one to three |
| click | Sparks either side of the speaker, bigger with more click |
| sub | The speaker's cone swells |
| hold | Waves keep coming while a note is held |

Nothing moves at rest. The screen's test measures 12 to 16 redrawn parts a frame while a pattern plays.

## Files

- `engine.cpp`, `core.h`, `tables.h`: the sound.
- `display.cpp`, `display.h`, `display_tables.h`, `panel.svg.fragment`: the screen. `tools/make_panel.py` writes
  the artwork and both tables files; run it after changing a number in it.
- `tests/`: the engine's and the screen's checks, run by `sdk.py test`.

**Not tested on an OP-XY.** It passes the SDK's machine checks and plays in its browser preview.

Licence: GPL-3.0-or-later ([text](../LICENSES/GPL-3.0-or-later.txt)), as the OP-1 plugin it is ported from.
The Clawd character belongs to Anthropic.
