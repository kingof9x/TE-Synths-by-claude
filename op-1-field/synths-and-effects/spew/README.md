# clawd spew

A glitch delay that jumps on the beat, after the punch-in effect of the same name in the ACD-TRP app. An effect for the OP-1 Field: pick it in a sound's effect list (**shift + T3**) or the master's on the mixer.

![spew](../docs/screens/spew.gif)

A short feedback delay, its two sides feeding each other, soft-clipped inside the loop. On every step its time jumps, with no fade, to one drawn at random: a few milliseconds (a metallic ring) or a 32nd or 16th note (a stutter in time).

| Knob | What it does | When picked |
| --- | --- | --- |
| blue: chaos | How often a step draws a ring instead of a stutter (20 to 80 %), and the ring's pitch | 50 |
| ochre: feedback | 0.45 to 0.88 round the loop | 55 |
| grey: rate | How often it steps, 15 rates: 1/1, 1/2, 1/4, 1/8., 1/8, 1/16., 1/8t, 1/16, 1/32., 1/16t, 1/32, 1/32t, 1/64, 1/64t, 1/128 (t triplet, . dotted) | 1/16 |
| red: mix | 0 the sound untouched. At 100 the dry sound ducks to 58 % and the effect comes in at 85 %, as in the app | 100 |

## Shift: a send for each tape track

![the page with shift held](../docs/screens/spew_shift.png)

Hold **shift** and the four knobs become sends for tape tracks 1 to 4: how much of each goes into the effect, 0 to 100 %, 2 % a detent, 100 to begin with. A track at 0 plays on dry.

- They work on the **master** effect while the tape moves. On a sound's own effect there are no tape tracks to choose from, and the page says "master".
- The unit hands the master effect one finished mix, so the effect reads the four tracks' own sound where the firmware keeps it (after level and pan) and takes out of its input what a send holds back. The mix you hear dry is not touched.
- They need open-field's base 65 (to keep the values) and 71 (to know the tape moves). On an older base every track goes in whole.
- Not known without a unit: if the master EQ comes before the effect and is not flat, a little of a held back track may still reach it. Tracks 5 to 8 of the `8 tracks` pack always go in whole.

## The page

A big Clawd stands side on and spews what the effect does out of its mouth, which opens as wide as the sound is loud.

- A stutter throws blocks, a burst for each repeat; a ring sprays sparks.
- Small Clawds fly among them. They and some of the blocks are gone from one spot and there at another, with an outline left behind and a trail between. Chaos makes that more frequent.
- A small Clawd that lands so opens a tunnel: plain frames rush out from the spot to the edges, behind everything. Feedback sets how many and for how long.
- With chaos, feedback, rate and mix all past 75 the picture tears into bands that slip sideways, fully so from 95.
- Switched off, Clawd shuts its eyes and smokes.

What happens is `common/spewscene.h` and how it is drawn `common/spewdraw.h`, both shared with the original OP-1. A picture takes about 450 paint calls at most, and 750 when it tears (counted on a computer; how long that takes on a unit is not known).

## The punch-in

**T3** on its page is the punch-in. On: the input opens over 18 ms and a step falls at once. Off: the input closes over 65 ms, the feedback drops to 0.42, the dry sound is whole again and the loop rings out.

## What changed from the app

- **Stutters stay on the beat.** In the app, chaos scaled the 1/32 and 1/16 lengths too, which took them off the grid. Here chaos only moves the ring's pitch and how often a ring is drawn.
- **Rate is new**: the step can be anything from a whole bar to a 128th, not only a sixteenth. Version 1 had three rates on this knob: a sound saved with 1/16 keeps it, one saved with 1/8 or 1/32 comes back at the nearest end and needs setting again.
- **The key latches.** The app's button is held; an effect here is switched on and off.
- **Steps count from the switch-on.** The unit tells an effect the tempo but not where the beat is. Switch it on on the beat and it stays there.
- **Dropped**: the app's 1.2 s tail limit and buffer clear. The tail dies by itself (the test checks silence within 4 s from the worst case).
- Kept as described: the five delay times, the soft clip in the loop, the two sides feeding each other, the envelope times, the feedback range and the release.

Notes: 128 KiB of working memory a place. The CPU figure in `recipe.json` (70,000 cycles a block) is an estimate.
