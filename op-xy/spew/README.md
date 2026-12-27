# Spew

A glitch delay that jumps on the beat, after the SPEW effect in the developer's ACD-TRP app. A short feedback delay, its two
sides feeding each other through a soft clip; on every step its time jumps, with no fade, to a metallic ring of a
few milliseconds or to a 32nd or 16th note stutter, drawn at random. The same sound code ([`fxcore.h`](fxcore.h))
runs in our OP-1 Field and original OP-1 builds.

| Encoder | Control |
| --- | --- |
| 1 | **chaos**: moves the ring's pitch (6, 11 and 15 ms times 0.55 to 1.45) and how often a ring is drawn (20 to 80 %) |
| 2 | **feedback**: 0.45 to 0.88 while sound comes in |
| 3 | **rate**: how often it jumps: 1/1, 1/2, 1/4, 1/8., 1/8, 1/16., 1/8t, 1/16, 1/32., 1/16t, 1/32, 1/32t, 1/64, 1/64t or 1/128 (t triplet, . dotted) |
| 4 | **dry**: the OP-XY's own dry level for the send |

Each track's own share of it is on that track: an OP-XY send effect hears one mix of what every track sends it, and
each track has a send amount for it on its own mix page. So the per track sends our OP-1 builds have on shift are
already the OP-XY's own, and nothing was added for them here.

## What changed from the app

- **The send is the punch-in.** The app held a pad; here the gate opens (18 ms) while sound reaches the send and
  closes (65 ms) when it stops. Closed, the feedback falls to 0.42 and what is in the lines rings out, as in the app.
- **It is in time.** While the sequencer plays the jumps fall on its steps; stopped, the effect counts steps itself
  at the project's tempo. The stutters are exactly a 32nd or a 16th: chaos no longer stretches them off the grid.
- **No runaway.** Every feedback is below 1 with a soft clip in the loop, and the tail ends in exact silence; the
  app's 1.2 s cut-off and buffer clear are not needed.
- **No ducking.** A send effect returns only the wet sound; turn **dry** down for the app's ducked dry.

![The page](../pictures/spew.gif)

## The screen

A big Clawd, side on, spews what the effect does out of its mouth, which opens as wide as the sound is loud: blocks
for a stutter, a burst for each repeat, and sparks for a ring. Small Clawds fly among them. They and some of the
blocks vanish and turn up elsewhere (more often with **chaos**), and where a small Clawd lands so, frames rush out from
the spot to the edges, behind everything (more of them, for longer, with **feedback**). With chaos, feedback and rate
all past three quarters the picture tears into bands that slip sideways. **dry** has no part in that: it belongs to
the mixer. When the sound stops Clawd shuts its eyes and smokes a moment. Nothing moves at rest.

It is the same scene as on our OP-1 builds ([`spewscene.h`](spewscene.h)) with fewer things in the air: the OP-XY pays
for every shape that changes, so each frame moves only part of the picture. It stays at about 20 changed shapes a
frame, the SDK's guide, with every control at its most.

## Putting it on an OP-XY

It is a send effect for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy):
add this folder as a machine in the SDK's browser builder or `python sdk.py build --machine <this folder>`, then
pick it on a send track. It has **not been run on an OP-XY**: it passes the SDK's checks (`python sdk.py test
--machine <this folder>`) and its own sound and screen tests on a computer.

## Things to listen for on a real unit

- **Send level.** The effect keeps its delay lines as 16-bit samples, so `definition.json` raises the send bus by
  11 bits (`busShift`). The SDK's docs give one observation of the bus level, not a figure; if loud sends flatten,
  lower it, and if quiet sends sound grainy, raise it.
- **CPU.** The SDK's estimate is about 9,000 to 11,900 instructions a block, against its guide of 30,000 for an effect.
