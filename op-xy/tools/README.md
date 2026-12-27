# Shared tools for the Clawd screens

- `pixelart.py`: helpers each machine's `tools/make_panel.py` uses to trace pixel art into outlines an OP-XY screen can draw, and to write the two-page header.
- `clawd_motion.h` is copied into each machine as `clawd_motion.h` (a machine folder must build on its own): how Clawd moves on a note.
- `fx_files.py`, `fx_xy.h`, `fx_page.h`, `fx_check.h`: what the tempo effects (sync delay, tape echo, spew) share. Each machine's `make_panel.py` copies them in, with `common/fxcore.h`, the sound code all three devices run.
- `fx_picture.py`: films those effects' pages for `pictures/`.
