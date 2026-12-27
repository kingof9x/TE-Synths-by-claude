# Trying the packs on an OP-1 Field

Back up the unit in disk mode first, and have open-field's `base.pack` installed. Then try one pack at a time: copy it
into `packs/` in disk mode, restart, and play it for a few minutes before you add the next.

| Order | Pack | Watch for |
| --- | --- | --- |
| 1 | clawd acid seq | Lowest risk: a sequencer with no audio code. |
| 2 | clawd syncdelay, clawd tape echo, clawd spew | With all knobs up on spew: clicks, or a slow screen. |
| 3 | clawd 808 bass, clawd acid rain | Clicks at the start of notes. |
| 4 | clawd 808 drums, clawd 909 drums | Crackle when many keys sound at once: their processor load is an estimate. |
| 5 | clawd stretch | The sample's speed, and its start and end points. |
| 6 | clawd macro osc | Crackle on the heavier models with FM up. |

The base switches off an engine that takes too long and logs the real figures about every 17 seconds
(`drum voices: ... most <m>`). To correct a pack, set `cycles` in its `recipe.json` to the measured peak plus about
11 %, and build it again. A line `loader: ... is left out` in the log says why a pack is missing from a list.

## If something goes wrong

1. Go to disk mode, delete the pack from `packs/`, and restart.
2. If the unit won't start, hold **help** while you power it on. That start skips every pack, and disk mode still
   shows `packs/`, so you can delete the bad one.
3. Sounds saved with a pack are silent until the pack is back. acid seq leaves a small file, `acid.bin`, in `user/pf/`.
4. From base 85, an engine that was switched off comes back from PERFS without a restart.
