# Sync Delay

A tempo-synced ping-pong delay: clean repeats on the OP-XY's own note lengths that bounce left and right.
The same sound code ([`fxcore.h`](fxcore.h)) runs in our OP-1 Field and original OP-1 builds.

| Encoder | Control |
| --- | --- |
| 1 | **time**: 1/32, 1/32 dotted, 1/16, 1/16 dotted, 1/8, 1/8 dotted, 1/4, 1/2 at the project's tempo |
| 2 | **feedback**: how much of each repeat goes round again, up to 0.95 |
| 3 | **spread**: 0 puts every repeat in the middle, full sends them left, right, left |
| 4 | **dry**: the OP-XY's own dry level for the send |

A new time is cross-faded in over 12 ms: no click and no pitch slide. The lines hold 2.97 s a side; a length longer
than that (a half note below 41 bpm) is halved so it stays in time. With no tempo it plays at 120.

![The page](../pictures/syncdelay.gif)

## The screen

Clawd claps each time a sound goes in, and a row of small Clawds, the echoes, answers: one a repeat, each dimmer,
as many as feedback lets you hear. They stand further apart the longer time is, each hops as its repeat sounds, and
spread parts the row into the left repeats (up) and the right ones (down). Nothing moves at rest.

## Putting it on an OP-XY

It is a send effect for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy):
add this folder as a machine in the SDK's browser builder or `python sdk.py build --machine <this folder>`, then
pick it on a send track. It has **not been run on an OP-XY**: it passes the SDK's checks (`python sdk.py test
--machine <this folder>`) and its own sound and screen tests on a computer.

## Things to listen for on a real unit

- **Send level.** The effect keeps its delay lines as 16-bit samples, so `definition.json` raises the send bus by
  11 bits (`busShift`). The SDK's docs give one observation of the bus level, not a figure; if loud sends flatten,
  lower it, and if quiet sends sound grainy, raise it.
- **CPU.** The SDK's estimate is about 6,400 instructions a block, against its guide of 30,000 for an effect.
