# OP-1 Field: 808 bass, drum kits and acid seq

[open-field](https://github.com/LaP0573/open-field) packs for the OP-1 Field (OS 1.7.3). The built `.pack` is in each folder.

| Folder | What it is |
| --- | --- |
| [`bass808/`](bass808) | The **clawd 808 bass** engine: a melodic sine bass synth. |
| [`drums808/`](drums808) | The **clawd 808 drums** engine: synthesized drums, one sound a key, in five kits. |
| [`drums909/`](drums909) | The **clawd 909 drums** engine: synthesized drums, one drum a key, in five kits. |
| [`seq/`](seq) | The **clawd acid seq** sequencer: 303-style lines of up to 64 steps, with a pattern on every key. |
| [`presets/`](presets) | The five kits of each drum engine as drum sounds, to copy into the unit's `drum` folder. |

`common/` holds what their pages share: `clawd.h` draws and moves Clawd, `screen.h` the text and shapes, `drumpanel.h`
the drum kits' knobs and presets. Install steps
are in the [main README](../../README.md#op-1-field).

## Build

`python build.py test` runs the PC tests (Linux or macOS, `g++` with `-m32`, Pillow). `python build.py fetch` and
`python build.py build` make the packs on Windows or macOS;
[GitHub Actions](../../.github/workflows/op-1-field.yml) does the same on Windows.

## For the open-field install page

[`catalog/`](catalog) holds what the open-field catalog needs for each pack: a picture, a manual, a notes file and a
ready-made entry. [catalog/README.md](catalog/README.md) says what is left to do before they can be sent in.

## Licences

Each folder has a `NOTICE`. No Teenage Engineering firmware or assets are included. Clawd is Anthropic's mascot. Its
motion here uses the timings of the mascot's own animations as Ayotomiwa Wale-Durojaye measured them in
[this article](https://tympanus.net/codrops/2026/05/05/reverse-engineering-claude-ais-mascot-animations-with-svg-and-gsap/).
