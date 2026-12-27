# Listing the packs on open-field as a beta

open-field's install page lists a pack once its entry, one small `.json` file, is in open-field's own repository. The pack,
picture, manual and notes stay here, on `main`: the page reads them from there each time it opens. The rules are in
open-field's [catalog guide](https://github.com/LaP0573/open-field/blob/main/docs/catalog.md#a-beta).

## Send all ten in one pull request

1. Merge everything here to `main` first. The entries follow `main`.
2. Get the ten entries: the `clawd *.json` files in [synths-and-effects/catalog/entries](synths-and-effects/catalog/entries)
   and [bass-drums-and-sequencer/catalog/entries](bass-drums-and-sequencer/catalog/entries).
3. Open <https://github.com/LaP0573/open-field/upload/main/catalog/packs>, signed in to GitHub. If GitHub asks, press
   **Fork this repository**.
4. Drag the ten files in. Leave their names as they are: each has to match the `id` inside it.
5. Title: `catalog: ten clawd packs as betas`. Press **Propose changes**, then **Create pull request**.
6. Paste the text below as the description. Add what you tried on your unit before you press **Create pull request**.

An `id` can never change after it is listed. Check the names before you send them.

## The pull request's text

```markdown
## Summary

Ten new packs as betas (`"stage": "beta"`, following `main`), all with Clawd on their pages. Only
`catalog/packs/clawd *.json` files are added.

| Pack | Kind | What it is |
| --- | --- | --- |
| clawd acid rain | synth engine | A TB-303 voice (Open303) |
| clawd braids | synth engine | 47 synthesis models, based on Braids by Emilie Gillet |
| clawd stretch | synth engine | Plays a clip from the tape, repitched or stretched to the tempo |
| clawd 808 bass | synth engine | A long sine bass |
| clawd 808 drums | drum engine | A synthesized 808-style kit |
| clawd 909 drums | drum engine | A synthesized 909-style kit |
| clawd acid seq | sequencer | A generated 303-style line on every key |
| clawd delay | effect | Clean repeats in time with the tempo |
| clawd tape echo | effect | A tape echo in time with the tempo |
| clawd spew | effect | A glitch delay that jumps on the beat |

Source, manuals and notes: https://github.com/kingof9x/TE-Synths-by-claude/tree/main/op-1-field

## How to test

Each pack's manual says where it is on the unit and what its knobs do. The drum kits need base 65 or later and the effects' track sends base 71.

## Hardware testing

OP-1 Field, OS 1.7.3, open-field 0.58 (base 88). Earlier builds of these packs were installed and played there. The
builds listed here have passed their tests on a computer only: <say here what you have tried since, and what you have not>.

`python -I tools/catalog_check.py --files <the ten packs>` says `ok` for all ten entries.

## Credits / prior art

- clawd acid rain: Acid Rain by frankoooooooo (MIT), Open303 by Robin Schmidt.
- clawd braids: based on Braids by Emilie Gillet (MIT), by way of the Open-XY core
  machines. An independent port, not affiliated with or endorsed by Mutable Instruments.
- clawd stretch is AGPL-3.0-only.
- clawd spew: after the SPEW punch-in effect of the ACD-TRP app.
- Made with Claude. Clawd is Anthropic's mascot.

No firmware material is included.
```

## Check the entries

From a copy of open-field, with the ten entries copied into its `catalog/packs/` and the ten `.pack` files in one folder:

```
python -I tools/catalog_check.py --files <that folder>
```

After the merge to `main`, `python -I tools/catalog_check.py --fetch` checks what the page will really read.

## After they are listed

- **A new build:** raise `version` in the pack's `recipe.json`, build, commit the `.pack` and add a dated note to its
  `changes.json`, all in one push to `main`. Testers get it with no pull request on open-field.
- Testers report problems in [this repository's issues](https://github.com/kingof9x/TE-Synths-by-claude/issues).
- A beta whose newest note is over 90 days old shows dimmed.
- **Going stable:** a pull request on open-field that takes `stage` and `report` out of the entry.
