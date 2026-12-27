# For the open-field catalog

What each pack needs to be listed on the [open-field install page](https://lap0573.github.io/open-field/), as
open-field's [catalog guide](https://github.com/LaP0573/open-field/blob/main/docs/catalog.md) asks for it.

| Here | What it is |
| --- | --- |
| `<pack>/picture.png` | The pack's picture on its tile: the scene from its own screen on a clear ground, turned for light mode |
| `<pack>/manual.md`, `<pack>/screen.png` | The manual owners read on the install page and on the unit |
| `<pack>/changes.json` | What each version brings |
| `entries/<pack>.json` | The catalog entry, ready to copy to open-field's `catalog/packs/` |
| `make_icons.py` | Makes the pictures again from each `screen.png` (`python3 catalog/make_icons.py`, needs Pillow) |
| `../bass808`, `../drums808`, `../drums909`, `../seq` | Each holds its built `.pack` file, which its entry points at |

The packs here: 808 bass, 808 drums, drums909 (909 drums) and acid seq.

## Before sending them in

1. **Try each pack on an OP-1 Field.** None has run on a unit yet. open-field asks every author to say what was
   tested on hardware, and its reviewer tests on a unit too. Each manual carries a "not yet tried" note: take it out
   of a manual once its pack works.
2. **Make this repository public.** The install page downloads a pack from its author's public GitHub repository;
   it cannot read a private one. This repository was private on 26 December 2026.
3. **Merge this to `main`.** The entries follow `main`, so the install page reads the pack, picture, manual and notes
   from there. Nothing can be listed from a branch that is not merged.
4. Check the entries against the packs, from a copy of open-field:

   ```
   cp <this repo>/catalog/entries/*.json <open-field>/catalog/packs/
   python -I tools/catalog_check.py --files <a folder holding the four .pack files>
   ```

   Every entry should say `ok`. (They did on 26 December 2026, against open-field as it stood that day.)
5. Open one pull request on [LaP0573/open-field](https://github.com/LaP0573/open-field) for each pack, adding only
   `catalog/packs/<pack>.json`. Say what the pack does, what you tested on your unit and that the source is here.

## What the entries say

- `"stage": "beta"`: the pack shows in the install page's beta tab, where owners are told nobody reviews its builds.
  That fits a pack that is new on hardware. Take the line out (and `report`) in a later pull request to go stable.
- `"follow": "main"`: a new `.pack` pushed to `main` with a higher version reaches owners with no pull request there.
  Add a note for the version to the pack's `changes.json` in the same push.

## Keeping the packs right

GitHub Actions builds the packs and they are committed beside their sources. After a change to a pack's source: raise
`version` in its `recipe.json`, commit the newly built `.pack`, and add the version's note to its `changes.json`.
