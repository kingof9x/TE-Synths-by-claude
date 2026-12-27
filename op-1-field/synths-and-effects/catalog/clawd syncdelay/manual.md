# clawd syncdelay

Clean repeats in time with the tempo that bounce left and right.

![Clawd claps and a row of small Clawds answers](screen.png)

> A beta. An earlier build played on an OP-1 Field; this one has only passed its tests on a computer. Please report what you find.

## Pick it

`shift` + `T3`

Choose **clawd syncdelay** in a sound's effect list, or as the master effect on the mixer.

## The knobs

- `blue`: time, a note length of the tempo
- `ochre`: feedback, 0 to 95 %
- `grey`: spread, 0 in the middle, 100 all the way left and right
- `orange`: mix, 0 untouched, 100 repeats only

## The times

```
1/32  1/16t  1/16  1/8t  1/16.  1/8
1/4t  1/8.   1/4   1/4.  1/2
```

t is a triplet and a dot is dotted. A new time fades in over 12 ms, with no click and no pitch slide.

## Switch it off

`T3`

On its page, T3 switches it off: the repeats ring out and nothing new goes in.

## Sends, on shift

- `shift` + `blue`, `ochre`, `grey`, `orange`: how much of tape tracks 1, 2, 3 and 4 goes into the effect, 0 to 100

Hold shift to see them. They work where the whole tape can be heard: on the master effect, while the tape plays. At 0 a track still plays, just without the effect. In a sound's own effect they do nothing.

> The sends need an up to date open-field base: 65 to keep their values, 71 to know the tape is running. Without it the effect hears everything.

## The page

Clawd claps when a sound comes in, and each small Clawd hops when its repeat sounds. They stand as far apart as the time is long, and dimmer with less feedback.
