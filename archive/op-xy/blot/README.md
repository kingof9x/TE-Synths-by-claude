# Blot

A TB-303 style synth for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy):
a saw or square into a resonant four-pole filter with a decaying envelope, accent and drive.

It is **blot** by pcppcp, from [op1r](https://github.com/pcppcp/op1r) (custom firmware for the original OP-1), by way
of our OP-1 Field port ([archive/op-1-field/blot](../../op-1-field/blot)). The
filter is the TB-303 mode of Robin Schmidt's Open303.

| Encoder | Page 1 | Page 2 (press any encoder) |
| --- | --- | --- |
| 1 | **cutoff**: 30 Hz to 15 kHz | **wave**: saw to square |
| 2 | **reso**: resonance | **accent**: sweeps the filter further, decays faster and plays louder |
| 3 | **env mod**: how far the envelope opens the filter, 0 to 5 octaves | **drive**: 1x to 3x into a soft clip |
| 4 | **decay**: the envelope's time, 40 to 640 ms | (decay again) |

**Accent** is a control here, not how hard you play: leave it at 0 and lock it up on the steps you want accented.
**Slide** is the OP-XY's own portamento: with the track in mono or legato, overlapping notes glide, and the filter
carries on from note to note as on a 303.

## What the port changed

blot ran at 88.2 kHz on the OP-1; the OP-XY runs at 44.1 kHz. The filter's tables are worked out again for 44.1 kHz
from the same Open303 formulas, and it rings at the same frequencies as blot's across the cutoff's range (checked
against a model of both). Running blot's filter twice a sample instead was exact but cost twice the SDK's guide for a
voice. The SDK's estimate for this version is about 14,900 instructions a voice a block, against a guide of 15,000.

The engine is quiet by the SDK's scale, as blot is, so it asks for 12 dB of output gain (`outputGainDb`).

## The screen

Clawd, in a beret, paints an ink blot on a folded page.

| Control | What it changes on the screen |
| --- | --- |
| cutoff | The blot's size |
| reso | Spikes above and below the blot, taller with more |
| env mod | How far each note swells the blot |
| decay | How long the blot takes to shrink back |
| wave | The lobes turn from round to square, a pair at a time |
| accent | Droplets fly off on each note, up to eight; above half, the blot flashes white |
| drive | Drips under the blot, longer with more |

Nothing moves at rest. The screen's test measures 12 to 18 redrawn parts a frame while a pattern plays.

## Files

- `engine.cpp`, `core.h`, `tables.h`: the sound.
- `display.cpp`, `display.h`, `display_tables.h`, `panel.svg.fragment`: the screen. `tools/make_panel.py` writes
  the artwork and both tables files; run it after changing a number in it.
- `tests/`: the engine's and the screen's checks, run by `sdk.py test`.

**Not tested on an OP-XY.** It passes the SDK's machine checks and plays in its browser preview.

## Licence

GPL-3.0-or-later, as blot's ([text](../../../op-xy/LICENSES/GPL-3.0-or-later.txt), [blot's notice](vendor/NOTICE)). blot's notice
gives an extra permission to combine it with the OP-1's firmware; it does not name the OP-XY's. Building this into
firmware for your own OP-XY is fine under the GPL. Passing on a built OP-XY firmware that contains it would need
pcppcp's permission.

The Clawd character belongs to Anthropic.
