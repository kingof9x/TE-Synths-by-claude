# clawd acid seq

A sequencer that makes up acid bass lines of up to 64 steps and keeps one on every key, the way the finger sequencer does. Made for clawd acid rain, and it plays any synth engine.

![The 24 keys and the chosen key's pattern as rooftops](screen.png)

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

- `blue`: a new pattern in the chosen key
- `ochre`: the next page of knobs
- `grey`: new notes only
- `orange`: new rhythm only

`shift` and a press of blue fills every key. `shift` and a press of ochre goes back a page.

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

## With acid rain

Set acid rain's accent and slide to auto. Accented steps are sent at velocity 100 or more, and a slide is a note that overlaps the next.

## The page

Each step is a rooftop: its height is the pitch and its width the length. Red steps are accented, a slope is a slide and water is a rest. Clawd runs along the step playing. A longer pattern shows 16 steps at a time, and the top right says which.
