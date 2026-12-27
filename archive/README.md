# Archive

Finished or replaced work, kept so nothing is lost. It is not on the web page or in the downloads, and the automatic
checks don't build it.

## Blot, finished on all three devices

A TB-303 style synth from pcppcp's op1r.

| Device | Folder | Ready to use |
| --- | --- | --- |
| OP-1 Field | [`op-1-field/blot`](op-1-field/blot) | [`blot.pack`](op-1-field/blot/blot.pack), with its manual and icon in [`catalog`](op-1-field/blot/catalog) |
| Original OP-1 | [`op-1/blot`](op-1/blot) | [`clawd_blot.op1p`](op-1/blot/clawd_blot.op1p), with its sounds in [`presets`](op-1/blot/presets) |
| OP-XY | [`op-xy/blot`](op-xy/blot) | Source only, like every OP-XY machine |

To build or test one again, copy its folder back beside the others, because it uses their shared files:

| Copy | To | Then |
| --- | --- | --- |
| `archive/op-1-field/blot` | `op-1-field/synths-and-effects/blot` | `python3 build.py test blot` in `synths-and-effects` |
| `archive/op-1/blot` | `op-1/plugins/blot` | `python3 build.py check blot` in `op-1` |
| `archive/op-xy/blot` | `op-xy/blot` | the `sdk.py test` step in [the OP-XY README](../op-xy/README.md) |

## Older OP-1 Field versions

The first ports, each with its own build script. Their READMEs were written for the earlier repository, so folder names
in them can differ.

| Folder | What it is | Replaced by |
| --- | --- | --- |
| [`acid-rain`](op-1-field/older/acid-rain) (was `pack`) | The first Acid Rain port | [acid rain](../op-1-field/synths-and-effects/acidrain) |
| [`blot`](op-1-field/older/blot) | The first blot port | [`op-1-field/blot`](op-1-field/blot) |
| [`braids`](op-1-field/older/braids) | Mutable Instruments Braids with 15 models | [macro osc](../op-1-field/synths-and-effects/macroosc), with 47 |
| [`timestretch-drums`](op-1-field/older/timestretch-drums) (was `timestretch`) | A drum engine: each of the 24 keys plays its slice of the kit's sample in time | Nothing. The current [timestretch](../op-1-field/synths-and-effects/timestretch) is a synth |

## Browser demo

[`browser-demo/index.html`](browser-demo/index.html) is one page with a tab for each of the first engines. Download it
and open it in a browser.

## Licences

Each folder keeps its own `NOTICE` or `LICENSE`. Blot is GPL-3.0-or-later on every device: the original OP-1 version is
covered by [`op-1/LICENSE`](../op-1/LICENSE) and [`op-1/NOTICE`](../op-1/NOTICE), and the OP-XY version by
[the GPL text](../op-xy/LICENSES/GPL-3.0-or-later.txt).
