# acid rain

A TB-303 voice for the OP-1 Field, ported from
[Acid Rain](https://github.com/frankoooooooo/acid-rain) (OP-XY, commit `346a0de`) by frankoooooooo.
The sound is Robin Schmidt's [Open303](https://github.com/RobinSchmidt/Open303), in fixed point.

Pick it on a synth sound with **shift + T1**, then **acid rain**. Its sounds are in the sound browser,
in the folder **acid rain**, after the next restart: `rain`, `squelch`, `downpour`, `drizzle`,
`bubble`, `glide`, `storm` and `sub drip`.

| Knob | Turn | Shift + turn |
| --- | --- | --- |
| blue | cutoff (220 Hz to 5.6 kHz) | wave: saw to square |
| ochre | reso | sub: an octave under the note |
| grey | env mod | pH: 7.0 is clean, turn down for acid |
| red | decay (0.2 to 2 s) | drive |

**Accents and slides come from the notes**, so there is nothing to set. A note played hard (velocity 100 or more) is
accented. A note that starts while the last one is still held slides. [acid seq](../../bass-drums-and-sequencer/seq) plays both
that way, and so does any other sequencer or a MIDI keyboard.

Changed in version 5: shift had accent, slide and dew, and an *auto* that dealt accents and slides by chance. They are gone, and it is
louder. A sound saved with version 4 opens with those knobs' old places in wave, sub and drive, so set these again.

**Play it mono.** Its sounds set the play mode to mono with no portamento: Acid Rain slides by itself.

The page is Clawd in the rain under a smiley umbrella. Each note makes it hop and sends a ring out over the water:
cutoff sets the rings' spacing, reso how many, decay how long they last. Drive thickens the rain, env mod slants it, and
an accented note strikes lightning.

![The acid rain page](../docs/screens/acidrain.gif)

## How it is ported

`vendor/` is Acid Rain's DSP as it was made for the OP-XY, with v1.0.2's fix for the click at the start of a note
(commit `39be753`), and changed in one line (its one divide, done by shifts: a pack links no division). It runs at the OP-XY's rate, 64 frames at 44.1 kHz a block, and
[`common/port.h`](../common/port.h) brings each block up to the OP-1's 128 frames at 88.2 kHz.

Licences: MIT. Acid Rain's [LICENSE](vendor/LICENSE) and Open303's notice ([NOTICE](vendor/NOTICE)).
