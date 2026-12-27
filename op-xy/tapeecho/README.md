# Tape Echo

A tempo-synced tape echo: one line in the middle whose repeats darken or thin, wander a little in pitch and
saturate instead of running away. The same sound code ([`fxcore.h`](fxcore.h)) runs in our OP-1 Field and original
OP-1 builds.

| Encoder | Control |
| --- | --- |
| 1 | **time**: 1/32, 1/32 dotted, 1/16, 1/16 dotted, 1/8, 1/8 dotted, 1/4, 1/2 at the project's tempo |
| 2 | **feedback**: up to 0.98, through a soft clip |
| 3 | **tone**: below half the repeats get darker each time round, above half thinner |
| 4 | **dry**: the OP-XY's own dry level for the send |

A new time is slid to, as when a tape machine's speed changes, so the pitch bends while it moves. Wow (0.56 Hz) and
flutter (6.2 Hz) move the pitch by about 0.3 % at most. The line holds 2.97 s.

![The page](../pictures/tapeecho.gif)

## The screen

One strand of tape leaves the machine at the bottom, runs along the floor and up over Clawd, who feeds it back in at
the top in loops. While the tape sounds, each loop grows and shrinks and goes from round to wide to tall by itself, and
a sound that comes through blows it open. Each sound rides the tape all the way round in the time the echo takes, lights
the upper head as it is heard, and goes round again, dimmer each time. More feedback makes more loops. Tone sets the
tape's shade. Nothing moves at rest.

## Putting it on an OP-XY

It is a send effect for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy):
add this folder as a machine in the SDK's browser builder or `python sdk.py build --machine <this folder>`, then
pick it on a send track. It has **not been run on an OP-XY**: it passes the SDK's checks (`python sdk.py test
--machine <this folder>`) and its own sound and screen tests on a computer.

## Things to listen for on a real unit

- **Send level.** The effect keeps its delay lines as 16-bit samples, so `definition.json` raises the send bus by
  11 bits (`busShift`). The SDK's docs give one observation of the bus level, not a figure; if loud sends flatten,
  lower it, and if quiet sends sound grainy, raise it.
- **CPU.** The SDK's estimate is about 11,400 to 13,100 instructions a block, against its guide of 30,000 for an effect.
