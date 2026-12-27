# 808 Drums

A synthesized drum kit in the 808's manner for custom OP-XY firmware built with the
[Open-XY SDK](https://github.com/etcetc000/open-xy). It is a drum machine: 24 sounds on the 24 keys, no samples.

Ported from our 808 drums for the OP-1 ([plugins/drums808](../../op-1/plugins/drums808)): the same 24 sounds and the same
sound code, at the OP-XY's sample rate.

From the lowest key (F) up: kick, long kick, snare, rim shot, tight snare, clap, low tom, closed hat, mid tom,
open hat, high tom, cymbal, low conga, cowbell, mid conga, claves, high conga, maracas, hard kick, pedal hat,
floor tom, long open hat, short clap, short cymbal. Any key can be given any of the 24 sounds.

## Presets

Classic, boom, tight, electro and dusty: the same five kits as on the OP-1 Field and the original OP-1, in `presets/`. The builder installs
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

Clawd stands at the whole kit, 15 pieces, with a stick in each hand: kick, snare, rim, clap, hat, three toms, three
congas, cowbell, claves, maracas and cymbal. Clawd dashes to the piece you play. The stock four-knob header stays at the top.

| What happens | What the screen shows |
| --- | --- |
| A key plays | Its piece of the kit lights up, white as it is struck, and the stick lands on it. For a clap Clawd knocks the sticks together |
| Kick | The skin jumps and Clawd hops |
| Open hat | The top plate lifts while it rings |
| Cymbal | It swings while it rings |
| decay | How long the piece stays lit |
| snap | How many sparks fly off the hit, none to four |
| tone | How far the sparks fly |

The row of marks at the bottom is the 24 keys: the last one played is lit and the one selected is underlined.
The name of the last drum played is at the top left. Nothing moves at rest. The screen's test measures 6 to 9
redrawn parts a frame while a pattern plays.

## Files

- `engine.cpp`, `core.h`, `tables.h`, `drumkit.h`: the sound. `drumkit.h` is a copy of
  [tools/drumkit.h](../tools/drumkit.h), shared with the 909 kit.
- `display.cpp`, `display.h`, `display_tables.h`, `panel.svg.fragment`: the screen. `tools/make_panel.py` writes
  the artwork and both tables files, the sounds included; run it after changing a number in it.
- `tests/`: the kit's and the screen's checks, run by `sdk.py test`.

**Not tested on an OP-XY.** It passes the SDK's machine checks and plays in its browser preview. The SDK cannot
estimate a drum machine's processor load off the device, so that is unmeasured.

Licence: GPL-3.0-or-later ([text](../LICENSES/GPL-3.0-or-later.txt)), as the OP-1 plugin it is ported from.
The Clawd character belongs to Anthropic.
