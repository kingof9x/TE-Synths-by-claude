# clawd tape echo

A tape echo in time with the tempo: repeats that darken or thin, a pitch slide when the time changes, and a little wow and flutter.

![Clawd on a heap of spilled tape](screen.png)

> A beta. An earlier build played on an OP-1 Field; this one has only passed its tests on a computer. Please report what you find.

## Pick it

`shift` + `T3`

Choose **clawd tape echo** in a sound's effect list, or as the master effect on the mixer.

## The knobs

- `blue`: time, a note length of the tempo, 1/32 to 1/2
- `ochre`: feedback, 0 to 98 %
- `grey`: tone, 0 dark, 50 open, 100 thin
- `orange`: mix, 0 untouched, 100 echo only

> The loop soft-clips, so a lot of feedback thickens the sound and cannot run away.

## Turning time

A new time is slid to, as a tape machine changes speed, so the repeats bend in pitch on the way.

## Switch it off

`T3`

On its page, T3 switches it off and the repeats ring out.

## Sends, on shift

- `shift` + `blue`, `ochre`, `grey`, `orange`: how much of tape tracks 1, 2, 3 and 4 goes into the effect, 0 to 100

Hold shift to see them. They work where the whole tape can be heard: on the master effect, while the tape plays. At 0 a track still plays, just without the effect. In a sound's own effect they do nothing.

> The sends need an up to date open-field base: 65 to keep their values, 71 to know the tape is running. Without it the effect hears everything.

## The page

A tape machine whips its tape onto a heap of coils, and Clawd stands on the heap in headphones, whirling a loop overhead. Every sound throws Clawd up and runs down the tape as a bright bulge, one coil for each repeat. More feedback makes a deeper heap, and tone colours the tape: dark brown, tan, or thin blue.
