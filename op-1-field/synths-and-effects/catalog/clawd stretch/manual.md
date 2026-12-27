# clawd stretch

Plays a piece of your tape as a synth sound, two ways: repitch, like a tape, or timestretch, where the clip keeps to the project's tempo and the keys set its pitch.

![The clip's outline with Clawd between the markers](screen.png)

> A beta. An earlier build played on an OP-1 Field; this one has only passed its tests on a computer. Please report what you find.

## Pick it

`shift` + `T1`

On a synth sound, choose **clawd stretch** in the engine list. After the next restart its sounds are in the sound browser, in the folder **clawd stretch**: half speed, octave up, one shot, slice and back loop.

## Load a clip

1. In tape mode, mark a piece of tape and lift it.
2. Go to the synth sound that plays clawd stretch and open its page with `T1`.
3. Press drop. The clip's outline appears, and middle C plays it at its own pitch.

> The clip is saved with the sound and comes back about 4 seconds after a restart. Up to 12 s mono or 6 s stereo. A stereo clip plays as mono.

## The knobs

- `blue`: start marker
- `ochre`: end marker
- `grey`: pitch, -24 to +24 semitones
- `orange`: tempo, the clip's own tempo, 40 to 240 bpm

## With shift

hold `shift`, turn `blue`

- `blue`: play: loop or once
- `ochre`: reverse: off or on
- `grey`: mode: repitch or timestretch
- `orange`: volume

## Tempo

Set tempo to the tempo the clip was played at. When the project runs at another tempo the clip is played to fit: in repitch it speeds up or slows down like a tape, in timestretch only its timing changes.

> Stretching far makes sustained notes a little grainy.

## The page

The outline is the clip itself, lowest to highest sample in each of 432 columns. The start marker is blue, the end marker ochre and the playhead red.
