# clawd braids

47 synthesis models as a synth engine, based on Braids, the open-source module code by Emilie Gillet: from classic waves to plucked strings, bells, vowels and drums, with FM, bit and rate reduction and drift. Ported from Macro Osc for the OP-XY. An independent port: Mutable Instruments has no part in it.

![Clawd patched to two wheels of paisleys](screen.png)

> A beta. It passes its tests on a computer, and nobody has confirmed it on an OP-1 Field yet. Please report what you find.

## Pick it

`shift` + `T1`

On a synth sound, choose **clawd braids** in the engine list. After the next restart its sounds are in the sound browser, in the folder **clawd braids**: swarm, bell, fm bass, crushed and clouds.

## The knobs

- `blue`: model, 47 of them, named on the page
- `ochre`: timbre
- `grey`: color
- `orange`: fm depth

## With shift

hold `shift`, turn `blue`

- `blue`: fm ratio, x0.5 to x8
- `ochre`: bits, 16 down to 2
- `grey`: rate, 44.1 kHz down to 2.8 kHz
- `orange`: drift

## The models

In order as blue turns:

```
csaw mrph swsq fold buzz sqsb swsb sqsy swsy saw3 sqr3 tri3
sin3 ring swrm comb toy* zlpf zpkf zbpf zhpf vosm vowl vfof
harm fm   fbfm wtfm pluk bowd blow flut bell drum kick cymb
snar wtbl wmap wlin wtx4 nois twnq clkn clou prtc qpsk
```

Timbre and color do something different in each model, as on Braids.

## The page

`T1`

The model's name stands on top. Clawd is patched with cables to two mirrored wheels, each a pair of paisleys in a scalloped edge, after the art printed on the Braids module. They turn against each other on a field of typed characters. A wave runs round inside each paisley: the model gives its shape, timbre raises its overtones and color adds a second wave. FM shakes it, bits step it, rate holds it and drift rocks the wheels. A note swells the wave and makes Clawd hop.
