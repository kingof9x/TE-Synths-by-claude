# clawd delay

Clean repeats in time with the tempo that bounce left and right. An effect for the OP-1 Field: pick it in a sound's effect list (**shift + T3**) or the master's on the mixer.

![sync delay](../docs/screens/syncdelay.gif)

| Knob | What it does | When picked |
| --- | --- | --- |
| blue: time | 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4., 1/2 of the tempo (t triplet, . dotted). A new time fades in over 12 ms, with no click and no pitch slide | 1/8. |
| ochre: feedback | 0 to 95 % | 45 |
| grey: spread | 0 repeats in the middle, 100 bounces all the way left and right | 100 |
| red: mix | 0 the sound untouched, 100 repeats only | 30 |

## Shift: a send for each tape track

Hold **shift** and the four knobs become sends for tape tracks 1 to 4: how much of each goes into the effect, 0 to 100 %, 2 % a detent, 100 to begin with. A track at 0 plays on dry.

- They work on the **master** effect while the tape moves. On a sound's own effect there are no tape tracks to choose from, and the page says "master".
- The unit hands the master effect one finished mix, so the effect reads the four tracks' own sound where the firmware keeps it (after level and pan) and takes out of its input what a send holds back. The mix you hear dry is not touched.
- They need open-field's base 65 (to keep the values) and 71 (to know the tape moves). On an older base every track goes in whole.
- Not known without a unit: if the master EQ comes before the effect and is not flat, a little of a held back track may still reach it. Tracks 5 to 8 of the `8 tracks` pack always go in whole.

**T3** on its page switches it off: the repeats ring out and nothing new goes in.

The page: Clawd stands on a pillar of rock in a canyon at night. When a sound comes in, Clawd shouts, the shout crosses to the left wall, and the wall lights up and answers when the repeat sounds; the next repeat goes to the right wall, each dimmer by the feedback. The walls stand as far apart as the spread. Switched off, Clawd shuts both eyes and keeps quiet.

Notes: the repeats are kept at 16 bits (the dry sound stays at full depth). 512 KiB of working memory a place, 2.97 s a side; a time longer than that (a half note under 41 bpm) is halved so it stays in time. Stands on the unit's `delay`: without the pack a sound saved with it plays dry. The CPU figure in `recipe.json` (70,000 cycles a block) is an estimate from the compiled code, not a measurement.
