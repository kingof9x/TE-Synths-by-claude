# clawd acid seq

A sequencer that makes up acid bass lines of up to 64 steps and keeps one on every key, the way the finger sequencer does. Made for clawd acid rain, and it plays any synth engine.

![A map of the whole pattern, and Clawd running over its steps as rooftops](screen.png)

> A beta. An earlier build played on an OP-1 Field; this one has only passed its tests on a computer. Please report what you find.

## Pick it

On a synth sound, open the sequencer list and choose **clawd-acid-seq**, at the end.

## Play

1. Hold a key: its pattern plays from the next 16th.
2. Press another key: the line changes to that key's pattern without stopping.
3. Let it go with the first key still down: the first pattern comes back.

> With play set to latch, tap a key and its pattern plays on its own. `shift` and a key stops it.

## Choose a key for the knobs

hold `shift`, press a key

In hold mode this chooses the key without playing it, so you can change one pattern while another plays.

## New patterns

Press the knobs:

- `orange`: a new pattern in the chosen key
- `grey`: the pattern this key had before, up to five back
- `blue`: undo your last change, up to five back
- `ochre`: the next page of knobs

With `shift`: orange makes a new rhythm only, grey new notes only, blue a new pattern in every key, and ochre goes back a page.

## The four pages

| Page | blue | ochre | grey | orange |
| --- | --- | --- | --- | --- |
| make | type | density | steps | octaves |
| feel | accent | gate | swing | scale |
| play | root | trans | dir | jitter |
| keys | change | lock | auto | play |

## What they do

- type: 64 of them, in eight families
- density: how many of the steps play, in percent
- steps: the loop's length, 1 to 64
- gate: over about 120 %, long notes overlap and slide
- swing: 50 is straight, lower drags, higher rushes
- root: one note for every key, or the key you hold
- change: a new key takes over on the next step, at the bar's end, or from its start
- lock: keep notes, accents, gates or octaves when generating
- auto: a new pattern every 1 to 16 bars

Make belongs to the chosen key. Everything is saved about a second after you stop turning.

## The 64 types

| Types | Family | What it does |
| --- | --- | --- |
| 1 to 8 | free | wanders over the scale |
| 9 to 16 | acid | more and more classic acid |
| 17 to 24 | pulse | stays on the root |
| 25 to 32 | jump | throws the root between octaves |
| 33 to 40 | climb | runs up or down the scale |
| 41 to 48 | arp | chord tones, changing chord |
| 49 to 56 | riff | a short figure repeated |
| 57 to 64 | call | a question and an answer |

From 17 on, each type in a family has its own rhythm. Density 50 % plays just that rhythm, and more fills the gaps.

## With clawd acid rain

Nothing to set. Accented steps are sent at velocity 100 or more, which acid rain accents, and a slide is a note that overlaps the next, which acid rain glides into. Use one of its mono sounds.

## The page

Each step is a rooftop: its height is the pitch and its width the length. Red steps are accented, a slope is a slide and water is a rest. The pattern goes past Clawd as it plays, and a dashed post marks its first step. The strip above is a map of the whole pattern, up to 64 steps, with an orange mark under the step playing. The top right names the key the knobs are on, and the key playing when it is another.
