# 909 Drums

A synthesized drum kit in the 909's manner for custom OP-XY firmware built with the
[Open-XY SDK](https://github.com/etcetc000/open-xy). It is a drum machine: 24 sounds on the 24 keys, no samples.

Ported from our 909 drums for the OP-1 ([plugins/drums909](../../op-1/plugins/drums909)): the same 24 sounds and the same
sound code, at the OP-XY's sample rate.

From the lowest key (F) up: kick, long kick, snare, rim shot, bright snare, clap, low tom, closed hat, mid tom,
open hat, high tom, crash, soft kick, ride, low snare, short rim, ghost snare, short clap, hard kick, pedal hat,
floor tom, long open hat, ride bell, short crash. Any key can be given any of the 24 sounds.

## Presets

Classic, warehouse, tight, rave and dub: the same five kits as on the OP-1 Field and the original OP-1, in `presets/`. The builder installs
them beside the init preset.

Each key keeps its own four controls:

| Encoder | Control |
| --- | --- |
| 1 | **tune**: an octave down to an octave up |
| 2 | **decay**: a quarter to four times the sound's length |
| 3 | **tone**: dark to bright |
| 4 | **snap**: the click, the noise or the sizzle, by the sound |

A closed or pedal hat cuts a ringing open hat, as on the machine. The hats and cymbals are three times louder
than in the OP-1 plugin, where they sat far under the kick.

## The screen

Clawd, in shades and headphones, stands behind a table with a 909 on it, between two speaker stacks, with lamps
and a strobe overhead and a crowd in front. The stock four-knob header stays at the top.

| What plays | What the screen shows |
| --- | --- |
| Kick | The speakers' cones light and jump, and Clawd and the crowd jump |
| Snare, rim, clap | The strobe flashes |
| Hat | Two beams shine from under the strobe, pointing a new way on every hit; an open hat sweeps them while it rings |
| Tom | The 909's pads light |
| Crash, ride | A lamp each lights and swings while it rings, and Clawd leans toward it |
| decay | How long the light stays on |
| snap | How many sparks fly off the hit, none to four |
| tone | How far the sparks fly |

The row of marks at the bottom is the 24 keys: the last one played is lit and the one selected is underlined.
The name of the last drum played is at the top left. Nothing moves at rest. The screen's test measures 5 to 7
redrawn parts a frame while a pattern plays. The beams are white: the OP-XY screens keep to greys and Clawd's
orange.

## Files

- `engine.cpp`, `core.h`, `tables.h`, `drumkit.h`: the sound. `drumkit.h` is a copy of
  [tools/drumkit.h](../tools/drumkit.h), shared with the 808 kit.
- `display.cpp`, `display.h`, `display_tables.h`, `panel.svg.fragment`: the screen. `tools/make_panel.py` writes
  the artwork and both tables files, the sounds included; run it after changing a number in it.
- `tests/`: the kit's and the screen's checks, run by `sdk.py test`.

**Not tested on an OP-XY.** It passes the SDK's machine checks and plays in its browser preview. The SDK cannot
estimate a drum machine's processor load off the device, so that is unmeasured.

Licence: GPL-3.0-or-later ([text](../LICENSES/GPL-3.0-or-later.txt)), as the OP-1 plugin it is ported from.
The Clawd character belongs to Anthropic.
