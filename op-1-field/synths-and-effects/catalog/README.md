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
| [`../packs/`](../packs) | The built `.pack` files the entries point at |

The packs here: clawd acid rain, clawd macro osc, clawd stretch, clawd syncdelay, clawd tape echo and clawd spew.

How to send them in: [SUBMITTING.md](../../SUBMITTING.md).

## What the entries say

- `"stage": "beta"`: the pack shows in the install page's beta tab, where owners are told nobody reviews its builds.
  That fits a pack that is new on hardware. Take the line out (and `report`) in a later pull request to go stable.
- `"follow": "main"`: a new `.pack` pushed to `main` with a higher version reaches owners with no pull request there.
  Add a note for the version to the pack's `changes.json` in the same push.
- `clawd stretch` is AGPL-3.0-only: say so in its pull request.

## Keeping `packs/` right

GitHub Actions builds the packs on every push and fails if a file in `packs/` differs from what it built. After a
change to a pack's source: raise `version` in its `recipe.json`, take the new `.pack` from the build's log (the step
"Every pack as text") or its artifact, commit it to `packs/`, and add the version's note to `changes.json`.
