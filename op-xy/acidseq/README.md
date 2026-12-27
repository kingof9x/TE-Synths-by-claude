# Acid seq

A 303-style sequencer for the OP-XY in the manner of the OP-1's finger sequencer: **every key holds a generated acid
line**. It is a note player, so it sits on a track in front of whatever instrument the track has and plays that
instrument. The line generator is the one in our OP-1 Field and original OP-1 acid seq.

![The page](../pictures/acidseq.gif)

## Playing it

- **Hold a key** and its pattern plays. **Another key** changes to that key's pattern without stopping the line;
  let go and the pattern of the key still held comes back. 24 keys, 24 patterns; the keys repeat every two octaves.
- **A note in the track's own pattern acts like a held key.** Record or draw long notes into the track and the
  OP-XY's sequencer chains the patterns into a song, in time with everything else.
- **Shift + a key** chooses that key for the encoders without playing it.
- **Press an encoder**: the first undoes your last change (up to five back), the second changes page, the third brings
  back the line this key had before (up to five back) and the fourth makes a new line in the chosen key.
- **Shift + minus** makes a new line too, in every key with *new* set to *all*.
- **Shift + plus** opens and closes the edit view.

Press the second encoder to change between the two pages; hold Shift for the row under each.

| Page | Encoder 1 | Encoder 2 | Encoder 3 | Encoder 4 |
| --- | --- | --- | --- | --- |
| make (the chosen key's own) | **type** 1 to 64: the kind of line, below | **density** 0 to 100 %: how many steps sound | **steps** 1 to 64 | **octaves**: how far the line may leave its octave |
| make + Shift | **root**: *key* (the key held is the root) or C to B | **scale**, 12 of them | **swing**: 50 straight, lower drags every second step, higher rushes it | **change**: a new key takes over on the next *step*, at the *loop*'s end, or from its *start* |
| play | **accent**: how many | **slide**: how many | **gate**: note length, 10 to 200 % | **rate**: 1/8, 1/8t, 1/16, 1/16t, 1/32 |
| play + Shift | **play**: *hold* or *latch* | **new**: Shift + minus fills the *key* or *all* | **trans**pose, semitones | **dir**: forward, back, pendulum, random |
| edit view | **step** to edit | **note**: up and down the scale | **length**: rest, short, half, long, slide | **accent** on or off |

With *latch* a pattern keeps playing after the key is let go; the same key again stops it, another key takes over.
Everything, with every key's pattern and edits, is saved with the project (976 bytes a track). Up to 256 steps can be
written by hand, over all keys together, because that is what fits; past that the page says *edits full* and a new line
in a key frees its own. A project saved with the 16-step version is read, with its density and swing in the new measures.

## The 64 types

| Types | Family | What it does |
|---|---|---|
| 1 to 8 | free | wanders over the scale, freest at 1 |
| 9 to 16 | acid | more and more classic acid |
| 17 to 24 | pulse | stays on the root, with a turn at the end of each bar |
| 25 to 32 | jump | root and fifth, thrown between octaves |
| 33 to 40 | climb | runs up or down the scale |
| 41 to 48 | arp | chord tones; every second bar moves to another chord |
| 49 to 56 | riff | a short figure repeated, with a note changed now and then |
| 57 to 64 | call | half a bar asks, the other half answers |

From 17 on, the eight types of a family differ in rhythm and in how many steps their figure takes to come round. At
50 % density such a type plays exactly its rhythm; more fills the gaps.

## Accents and slides

A player can only start and stop notes on the track's instrument, so:

- **An accent is a loud note** (velocity 118 against 84). Give the instrument some velocity to filter or level.
- **A slide is an overlap**: the next note starts while the last still sounds. Set the instrument to **mono or
  legato with portamento** and it glides, as a 303 does; a polyphonic instrument plays the two notes together.

## The screen

The chosen key's pattern is a level that goes past Clawd as the line plays. Every step is a platform: higher for a higher note, wider for a longer one,
white for an accent, on dashed stilts, with a stair to the next where it slides; a rest is water. Behind it stand a
skyline in halftone dots and stars, as on the two OP-1 screens, but still, to keep the redraw small. Clawd hops from step to step (a
bigger hop on an accent). The line's end is joined to its start, where a post stands. The strip above is a map of the
whole line, up to 64 steps, with a line every 16 and an orange mark under Clawd's step. In the edit view the picture
follows the cursor. The text at the bottom names the chosen key, and the key playing when it is another. The header
follows what the encoders do. Nothing moves at rest.

## Putting it on an OP-XY

It is a note player for custom OP-XY firmware built with the [Open-XY SDK](https://github.com/etcetc000/open-xy):
add this folder as a machine in the SDK's browser builder or `python sdk.py build --machine <this folder>`, then
pick it as the track's player. It has **not been run on an OP-XY**. It passes the SDK's checks (`python sdk.py test
--machine <this folder>`) and its own tests on a computer, which play it through a stand-in for the firmware's note
player written from the SDK's documents (`tests/stock.h`).

## Things to check on a real unit

- **It relies on SDK features the SDK itself marks as not yet run on a device**: the player's step clock
  (`"experimental": ["step"]`), encoder turns, Shift + minus and plus, the note source, saving with the project and
  a player's own drawn page. If one of them misbehaves, that part of this player will too.
- **Timing starts from the key.** A player is not told where the song is, so a pattern's steps count from the
  press. Keys played by the track's pattern start on the grid; a key played by hand starts where the hand put it.
- **Held notes under a slide.** The note before a slide stays down until the slide's note ends. That is what makes
  a mono instrument glide, but it is worth hearing on each instrument.
- **A key held very long.** Each held key keeps one silent note due about two minutes ahead, renewed in time, so the
  firmware keeps the key. If a low quiet note ever sounds while a key is held for minutes, that renewal failed.
