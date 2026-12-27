# Stretch

One sample played as a loop that follows the project's tempo, for custom OP-XY firmware built with the
[Open-XY SDK](https://github.com/etcetc000/open-xy). It is a sample engine on the single sampler: load or record a
sample as on the stock sampler, then play it across the keys. Middle C plays it at its own pitch.

The loop runs at the project's tempo divided by the sample's own tempo. In **stretch** mode the tempo changes
only the speed and the key only the pitch. In **repitch** mode it works like tape: faster is higher.

Ported from our timestretch for the OP-1 ([plugins/timestretch](../../op-1/plugins/timestretch)): the same two-grain
stretch, at the OP-XY's sample rate, in stereo.

The OP-XY's own Timestretch engine lives on the drum sampler and uses the stock drum page, which a machine can't
draw on. This one sits on the single sampler so that it can have its own screen.

| Encoder | Page 1 | Page 2 (press any encoder) |
| --- | --- | --- |
| 1 | **start** of the loop in the sample | **play**: loop, or once through |
| 2 | **end** of the loop | **reverse**: off or on |
| 3 | **pitch**: two octaves down to two up, on top of the key | **mode**: stretch or repitch |
| 4 | **tempo**: the sample's own tempo, 40 to 240 bpm | |

Shift and an encoder turns it in fine steps. Shift and encoder 4 sets the sample's gain, as on the stock
sampler's page. Set **tempo** to the tempo the sample was recorded at and it plays in time with the project.

## The screen

The sample's own waveform runs across the top. The OP-XY tells a screen about a sample as 96 steps across it,
each with the lowest and the highest value the sample reaches in that step, and the screen draws every step
from its lowest to its highest, so no peak is missed. Nothing is drawn over it but the two markers. A sample
with nothing in it is a flat line.

A marker stands at each end of the loop. Clawd stands on the floor between them and holds them apart with a
rope, whose dashes spread as the loop grows. Each note makes Clawd hop, and lean the way the loop plays.
Nothing moves at rest. The screen's test measures 3 redrawn parts a frame while notes play.

There is no play line: a screen on the OP-XY can't see where in the loop a voice is, so it shows none rather
than a guessed one.

## Files

- `sample.cpp`, `core.h`, `tables.h`: the sound.
- `display.cpp`, `display.h`, `display_tables.h`, `panel.svg.fragment`: the screen. `tools/make_panel.py` writes
  the artwork and both tables files; run it after changing a number in it.
- `tests/`: the engine's and the screen's checks, run by `sdk.py test`.

**Not tested on an OP-XY, and not heard.** It passes the SDK's machine checks, and its tests check the speed and
pitch of what it plays. The SDK's browser preview doesn't play sample engines, so the pictures of this screen
come from running its drawing code on a computer. Things only a device can settle:

- whether the filled waveform draws filled: the SDK's guide allows it, but the other Clawd screens only reshape
  hollow outlines;
- whether the track's transpose reaches the engine through the key's pitch, as assumed here;
- the processor load of a voice, which the SDK can't estimate for a sample engine.

Licence: GPL-3.0-or-later ([text](../LICENSES/GPL-3.0-or-later.txt)), as the OP-1 plugin it is ported from.
The Clawd character belongs to Anthropic.
