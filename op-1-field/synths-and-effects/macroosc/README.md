# clawd braids

47 synthesis models for the OP-1 Field, based on Braids by Emilie Gillet and ported from Open-XY's
[Macro Osc](https://github.com/etcetc000/open-xy-core-machines/tree/v1.10.0/machines/macroosc) (OP-XY, v1.10.0),
with its linear FM, bit and rate reduction and drift.

Pick it on a synth sound with **shift + T1**, then **clawd braids**. Its five sounds are in the sound browser, in the folder
**clawd braids**, after the next restart: `swarm` (swrm), `bell`, `fm bass` (fm), `crushed` (fold) and `clouds` (clou).

| Knob | Turn | Shift + turn |
| --- | --- | --- |
| blue | model: csaw, mrph, swsq, fold ... qpsk (47) | fm ratio (x0.5 to x8) |
| ochre | timbre | bits (16 down to 2) |
| grey | color | rate (44.1 kHz down to 2.8 kHz) |
| red | fm depth | drift |

The models, in order: csaw mrph swsq fold buzz sqsb swsb sqsy swsy saw3 sqr3 tri3 sin3 ring swrm comb toy* zlpf zpkf
zbpf zhpf vosm vowl vfof harm fm fbfm wtfm pluk bowd blow flut bell drum kick cymb snar wtbl wmap wlin wtx4 nois twnq
clkn clou prtc qpsk. Macro Osc's [README](machine/README.md) says what each does.

The page: the model's name stands on top. Clawd is patched with cables to two mirrored wheels, each a pair of paisleys in a scalloped edge, after the art printed on the Braids module. They turn against each other on a field of typed characters. A wave runs round inside each paisley: the model gives its shape, timbre raises its overtones and color adds a second wave. FM shakes it, bits step it, rate holds it and drift rocks the wheels. A note swells the wave and makes Clawd hop.
The wheels are drawn by [`tools/paisley.py`](../../../tools/paisley.py), which writes `paisley.h`.

![The clawd braids page](../docs/screens/macroosc.gif)

## How it is ported

`machine/` is Macro Osc as it was made for the OP-XY, changed in two places: `machine/core.h` lets the delay-line
pool be sized, and the headers that used only `#pragma once` also have classic include guards (the build lays
`machine/` into the SDK's include folder, so a header can be reached by two paths). On the OP-XY all voices share sixteen 8 KiB slots (128 KiB); here each voice keeps one slot in its own
working memory (about 9 KiB a voice, six voices), so the pack itself stays small. Its hand-written Blackfin routines
(`machine/native/`) and the OP-XY SDK's division and memory helpers (`runtime/`) are linked into the pack, as the
OP-XY links them. It runs at the OP-XY's rate, 64 frames at 44.1 kHz a block, and
[`common/port.h`](../common/port.h) brings each block up to the OP-1's 128 frames at 88.2 kHz.

An independent port, not affiliated with or endorsed by Mutable Instruments.

Licences: MIT (Macro Osc, Braids and stmlib: [machine/vendor/LICENSE](machine/vendor/LICENSE)). The division helper
`runtime/divide.s` is GCC's runtime, GPL-3.0-or-later with the GCC runtime library exception
([runtime/runtime.LICENSE](runtime/runtime.LICENSE)), which allows it in any program.
