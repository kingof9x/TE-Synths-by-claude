# clawd spew

A glitch delay that jumps on the beat. On every step its time jumps to a metallic ring or to a stutter of a 32nd or 16th note.

![A big Clawd spewing blocks and small Clawds](screen.png)

> A beta. An earlier build played on an OP-1 Field; this one has only passed its tests on a computer. Please report what you find.

## Pick it

`shift` + `T3`

Choose **clawd spew** in a sound's effect list, or as the master effect on the mixer.

## Punch it in

`T3`

On its page, T3 is the punch-in. On: the input opens and a step falls at once. Off: the input closes and what is in the loop rings out.

> Steps count from the moment you switch it on. Switch it on on the beat and it stays on the beat.

## The knobs

- `blue`: chaos, how often a step is a ring and how high it rings
- `ochre`: feedback
- `grey`: rate, how often it steps: 15 of them from a whole bar (1/1) to 1/128, with triplets (t) and dotted (.)
- `orange`: mix, 0 untouched, 100 the full effect with the dry sound ducked

## Sends, on shift

- `shift` + `blue`, `ochre`, `grey`, `orange`: how much of tape tracks 1, 2, 3 and 4 goes into the effect, 0 to 100

Hold shift to see them. They work where the whole tape can be heard: on the master effect, while the tape plays. At 0 a track still plays, just without the effect. In a sound's own effect they do nothing.

> The sends need an up to date open-field base: 65 to keep their values, 71 to know the tape is running. Without it the effect hears everything.

## The page

A big Clawd stands side on and spews what the effect does. Its mouth opens as wide as the sound is loud.

- Blocks: a stutter, a burst for each repeat
- Sparks: a ring
- Small Clawds and some of the blocks vanish and turn up somewhere else. More chaos, more of that
- When a small Clawd lands like that, frames rush out from the spot. More feedback, more frames and for longer
- With chaos, feedback, rate and mix all past three quarters the picture starts to tear, and at the top it comes apart
- Punched out, Clawd shuts its eyes and smokes
