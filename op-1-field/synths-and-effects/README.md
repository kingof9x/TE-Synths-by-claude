# OP-1 Field: synths and effects

Three synth engines, three effects and a drum kit for the OP-1 Field, made as [open-field](https://github.com/LaP0573/open-field)
packs. The synth engines show up in the synth engine list (**shift + T1** on a synth sound), the drum kit in the drum
engine list (**shift + T1** on a drum sound), beside the unit's own engines.

| Folder | Engine | What it is |
| --- | --- | --- |
| [acidrain](acidrain) | clawd acid rain | A TB-303 voice (Open303, from Acid Rain for the OP-XY), that accents hard notes and slides between held ones. Its page is Clawd in the rain under a smiley umbrella |
| [macroosc](macroosc) | clawd braids | 47 models based on Braids by Emilie Gillet (Macro Osc for the OP-XY), with FM, bits, rate and drift |
| [timestretch](timestretch) | clawd stretch | Plays a clip lifted from the tape: like a tape, or timestretched to the project tempo |
| [playloopkit](playloopkit) | playloop kit | A drum kit: 24 synthesized drums in the style of PlayLoop FM, with crush kept per key. Not yet tried on a unit |

Each folder's README lists its knobs and where it came from.

## Effects

Three effects in time with the tempo, in the unit's effect lists (**shift + T3** on a sound, or the master's on the mixer):

| Folder | Effect | What it is |
| --- | --- | --- |
| [syncdelay](syncdelay) | clawd delay | Clean repeats that bounce left and right |
| [tapeecho](tapeecho) | clawd tape echo | A tape echo: repeats that darken, pitch slides, a little wobble |
| [spew](spew) | clawd spew | A glitch delay that jumps on every step to a metallic ring or a stutter |

Their sound code is `common/fxcore.h`, shared with the original OP-1 and OP-XY builds in
[`op-1`](../../op-1) and [`op-xy`](../../op-xy).

**Made for OS 1.7.3 with open-field installed.** open-field changes how the unit's firmware runs. It can stop the
unit from starting and void its warranty: use it at your own risk, and keep the
[open-field](https://github.com/LaP0573/open-field) instructions for getting back to stock at hand. Timestretch needs
an open-field base new enough to drop samples (base 39 or later), and playloop kit one that keeps a drum engine's own
values (base 65 or later); the other two run on the base that brings synth
engines.

## For the open-field install page

[`packs/`](packs) holds the built packs and [`catalog/`](catalog) what the open-field catalog needs for each: a picture,
a manual, a notes file and a ready-made entry. [catalog/README.md](catalog/README.md) says what is left to do before
they can be sent in.

## Installing

1. Take the `.pack` files you want from [`packs/`](packs).
2. Connect the OP-1 Field and open the open-field install page, https://lap0573.github.io/open-field/.
3. Add each `.pack` with **+**, then install as the page says.
4. Restart the unit. On a synth sound press **shift + T1**: the three synth engines are in the list. On a drum sound
   using the drum sampler, **shift + T1** shows `playloop kit`. Their sounds are in the
   sound browser, each in a folder named after its engine.

## Checking them on the unit

The engines' CPU budgets are estimates until measured on a unit. open-field writes each engine's peak cycles per
block to its log (`engine: '<name>' this period: ...`). Save the log (see open-field's docs on logs) after playing
six-note chords on each engine, and compare the peaks with the `cycles` in each `recipe.json` (30000 each for the synth engines; playloop kit logs `drum voices: 'playloop kit' this period: ...` against its 40000).

## Building

GitHub Actions builds the packs on every push ([op-1-field.yml](../../.github/workflows/op-1-field.yml)): on
Windows, with the Blackfin toolchain open-xy fetches, against the open-field and open-xy commits pinned in
[open-field.json](open-field.json). A second job builds each engine's test for a PC, plays notes through it and
renders its page; it uploads the WAVs and pictures as **test-sounds-and-screens**.

On a Windows or macOS machine with Python 3 and git:

```
python build.py fetch      # open-field, open-xy and the toolchain, at the pinned commits
python build.py build      # out/<engine>.pack
python build.py test       # PC tests (Linux or macOS, g++ with -m32): out/test
```

`common/` holds what the engines share: the OP-XY SDK headers the ported engines use, the 44.1 to 88.2 kHz
upsampler (`port.h`), the page's drawing helpers (`screen.h`, and `clawd.h` for Clawd and the scenery) and the PC stand-ins for the tests.

## Licences

Each engine keeps its source's licence: clawd acid rain and clawd braids MIT, clawd stretch AGPL-3.0-only, playloop kit MIT. `common/opxy` is the OP-XY SDK's,
MIT. The build script, workflow and the rest of `common/` have no licence chosen yet.
