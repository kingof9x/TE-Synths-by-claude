# clawd tape echo

A tape echo in time with the tempo. An effect for the OP-1 Field: pick it in a sound's effect list (**shift + T3**) or the master's on the mixer.

![tape echo](../docs/screens/tapeecho.gif)

| Knob | What it does | When picked |
| --- | --- | --- |
| blue: time | The same eleven note lengths as sync delay. A new time is slid to, as a tape machine changes speed: the repeats bend in pitch on the way | 1/8. |
| ochre: feedback | 0 to 98 %. The loop soft-clips, so a lot of it thickens instead of clipping | 55 |
| grey: tone | What each trip round the loop does: 0 dark (the top goes), 50 open, 100 thin (the bottom goes) | 35 |
| red: mix | 0 the sound untouched, 100 echo only | 35 |

## Shift: a send for each tape track

Hold **shift** and the four knobs become sends for tape tracks 1 to 4: how much of each goes into the effect, 0 to 100 %, 2 % a detent, 100 to begin with. A track at 0 plays on dry.

- They work on the **master** effect while the tape moves. On a sound's own effect there are no tape tracks to choose from, and the page says "master".
- The unit hands the master effect one finished mix, so the effect reads the four tracks' own sound where the firmware keeps it (after level and pan) and takes out of its input what a send holds back. The mix you hear dry is not touched.
- They need open-field's base 65 (to keep the values) and 71 (to know the tape moves). On an older base every track goes in whole.
- Not known without a unit: if the master EQ comes before the effect and is not flat, a little of a held back track may still reach it. Tracks 5 to 8 of the `8 tracks` pack always go in whole.

The tape's speed wanders a little by itself (wow and flutter). **T3** on its page switches it off: the repeats ring out.

The page: One strand of tape leaves the machine at the bottom, runs along the floor and up over Clawd, who feeds it back in at the top in loops. The loops are alive: each grows and shrinks and goes from round to wide to tall by itself, and a sound that comes through blows it open. Every sound rides the tape all the way round in the time the echo takes and goes back in as its repeat is heard, then round again, dimmer. Time takes Clawd further from the machine, feedback adds loops, and tone colours the tape: dark brown, tan, or thin blue.

How it differs from sync delay: one echo in the middle instead of left and right, repeats that change colour, pitch slides on a time change, and a loop that saturates. Feedback stops at 98 %, so it cannot run away.

Notes: 256 KiB of working memory a place (2.97 s). The CPU figure in `recipe.json` (60,000 cycles a block) is an estimate.
