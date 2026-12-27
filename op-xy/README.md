# OP-XY machines with Clawd screens

OP-XY machines for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy), each
with a Clawd screen in the OP-XY's greys with Clawd's orange. Each folder is one machine with its own README (controls
and what each one does on the screen). Pictures of the screens are in [pictures](pictures).

| Folder | Kind | What it is |
| --- | --- | --- |
| [acidrain](acidrain) | synth | Clawd Acid Rain (TB-303 voice) with a new screen and new second page (see below) |
| [macroosc](macroosc) | synth | Clawd Braids (Macro Osc, based on Braids by Emilie Gillet) with a new screen, sound unchanged (see below) |
| [bass808](bass808) | synth | Clawd 808 Bass: a long sine bass two octaves under the keys, port of the original OP-1 808 bass |
| [drums808](drums808) | drum | Clawd 808 Drums: 24 synthesized sounds on 24 keys, five presets |
| [drums909](drums909) | drum | Clawd 909 Drums: 24 synthesized sounds on 24 keys, five presets |
| [stretch](stretch) | sample | Clawd Stretch: a tempo-following loop on the single sampler, port of the original OP-1 timestretch |
| [syncdelay](syncdelay) | effect | Clawd Delay: tempo-synced ping-pong on a send |
| [tapeecho](tapeecho) | effect | Clawd Tape Echo: tempo-synced tape echo on a send |
| [spew](spew) | effect | Clawd Spew: a glitch delay that jumps on the beat; the send is the punch-in |
| [acidseq](acidseq) | player | Clawd Acid Seq: a note player with a generated 303-style line on every key |

**None of these has run on an OP-XY.** All pass the SDK's machine checks (`sdk.py test`). The SDK's notes on
[drawing on the device](https://github.com/etcetc000/open-xy/blob/staging/docs/display.md#drawing-on-the-device)
list ways the unit can draw differently from the preview, and custom firmware can stop a unit from starting: read
Open-XY's caveats first.

## Acid Rain and Macro Osc

These two have their screens redrawn around Clawd. Macro Osc's sound, controls and saved sounds are the original's.
Acid Rain is louder and has a new second page, wave, sub, pH and drive, in place of accent, slide, pH and dew: accents and
slides are left to the notes (its presets are legato with portamento and sensitive to velocity). A sound saved with the original opens with other values on that page.

| Folder | Engine | From | Screen |
| --- | --- | --- | --- |
| [acidrain](acidrain) | Acid Rain, a TB-303 voice | [frankoooooooo/acid-rain](https://github.com/frankoooooooo/acid-rain) at `bffa5ea` | Clawd in the rain under an acid smiley umbrella. Each note lands as rings on the water: cutoff spaces them, reso adds more, decay keeps them longer. Env mod leans the rain, drive makes it pour and, past half, brings lightning |
| [macroosc](macroosc) | Macro Osc, Mutable Instruments Braids | [etcetc000/open-xy-core-machines](https://github.com/etcetc000/open-xy-core-machines) at `46feb22` | Clawd is patched with cables to two turning wheels of paisleys, after the art printed on the Braids module. A wave runs round inside each paisley: the model shapes it, timbre raises its overtones, color adds a second wave, fm shakes it, bits step it, rate holds it, drift bends it |

Each keeps its original machine ID (`acidrain`, `macroosc`), so build it **in place of** the original, not beside it.
Both draw correctly in the SDK's browser preview.

## Sounds

Acid Rain, Braids, Stretch, 808 Bass and the two drum kits each ship five presets in their `presets` folder: the
same five, by name, as on the OP-1 Field and the original OP-1. The builder installs them beside the machine's init preset.
[`tools/make_presets.py`](tools/make_presets.py) writes them from the SDK's own init preset. The six presets Acid Rain came
with are left out, so every synth has the same five.

## How the pixel art fits an OP-XY screen

The OP-XY draws outlines, not pixels. So:

- Every part is boxes on a grid traced into one outline (`tools/pixelart.py`), each a single shape of at most 64 points.
- Scenery that never moves (clouds, hills, the umbrella, Clawd's legs) is plain artwork. Only what moves is a node the
  screen code places: 68 on acid rain, 43 on braids.
- The unit redraws only what changed, and the SDK asks for about 20 changed parts a frame or fewer and none at rest. Rain
  drops fall a row at a time at their own pace, rings grow in whole steps, and braids' two wheels take turns. Acid
  rain's test measures 9 to 14 a frame while playing and 0 at rest.
- A reshaped outline can't be filled, so braids' waves are thin closed outlines with a heavy line.
- The greys are the OP-XY's own; Clawd's orange is the only colour.

## How Clawd moves

`tools/clawd_motion.h` (copied into each machine) follows the timing of the Claude mascot's own animations as rebuilt by
Ayotomiwa Wale-Durojaye ([Codrops](https://tympanus.net/codrops/2026/05/05/reverse-engineering-claude-ais-mascot-animations-with-svg-and-gsap/)):
feet planted, the body leaning 3 degrees and 3 px with the eyes looking 3 px further, easing out over about 0.4 s; a hop
that squashes down, rises and falls with eased timing. The legs are still artwork behind the body, so a dip hides more
of them and a rise shows more.

## Working on a screen

With the Open-XY SDK checked out beside this repository (Python 3.11+, Node 22, Clang with `wasm-ld`):

```sh
python3 op-xy/acidrain/tools/make_panel.py                       # after changing the artwork
python ../open-xy/sdk.py test --machine op-xy/acidrain           # checks and host tests
python ../open-xy/sdk.py preview --machine op-xy/acidrain --out ../open-xy/local/acidrain-001
python ../open-xy/tools/serve_harness.py --preview ../open-xy/local/acidrain-001   # play it in a browser
```

To put one on a unit, follow Open-XY's [build guide](https://github.com/etcetc000/open-xy/blob/staging/docs/build.md).

## Licences

Acid Rain and Macro Osc keep their sources' licence (MIT, with the notices in their folders). The drum kits and
the machines ported from the original OP-1 plugins are GPL-3.0-or-later (texts in [LICENSES](LICENSES)). The Clawd
character belongs to Anthropic.
