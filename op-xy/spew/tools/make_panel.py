#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: a big Clawd, side on, its jaw hinged at the back, spews blocks, sparks and
small Clawds out of its mouth. Frames rush out behind it all when a small Clawd lands.
The big Clawd is there twice: whole, with a jaw that moves, and cut into bands with the
mouth open, for the torn picture near the most of every knob.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "tools"
sys.path.insert(0, str(TOOLS))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, outline  # noqa: E402
import fx_files  # noqa: E402
fx_files.refresh(ROOT)
(ROOT / "spewscene.h").write_text(fx_files.scene_text())

BOLT = "#F5CF3A"            # the one colour besides Clawd's orange: the smiley yellow, for the bolts
S = 13                      # the big Clawd's unit, px
LEFT, BASE = 43, 215        # its body's left edge, and the ground
TOP = BASE - 10 * S         # its body's top, the mouth shut
MOUTH = 204                 # where the mouth is, from the left
SCENE_TOP, SCENE_BOTTOM = 40, 218
PLACES, GHOSTS, FRAMES, BARS, PUFFS, BANDS = 20, 6, 8, 8, 4, 10
BLOCK, SMALL = 16, 3        # a block's drawn side, and a small Clawd's unit

panel = Panel("spew")
at = {}
count = 0


def group(name, points, fill, stroke=None, width=0.5, copies=1, origin=(0, 0)):
    """`copies` nodes of one outline, their places counted on from the last group's."""
    global count
    at[name] = count
    for _ in range(copies):
        panel.node(count, points, origin, fill, stroke=stroke, width=width, hidden=True)
        count += 1


def units(boxes):
    """Boxes in the big Clawd's units, from its body's top left with the mouth shut."""
    return outline([(LEFT + x * S, TOP + y * S, w * S, h * S) for x, y, w, h in boxes], S)


panel.note("The floor.")
floor_dots = dots(panel, 216, 217, lambda x, y: 0.3, step=8)

panel.note("The tunnel: frames of the whole picture, about its middle.")
W, H = 480, SCENE_BOTTOM - SCENE_TOP
group("frame", box(-W / 2, -H / 2, W, H), "none", stroke=GREY, width=2, copies=FRAMES)
panel.note("Smoke, while the last of the sound goes.")
group("puff", box(-6, -6, 12, 12), MID, copies=PUFFS)
panel.note("Teleports: what is left where something was, two outlines where it lands, and a step on the way.")
group("gone", box(-BLOCK / 2, -BLOCK, BLOCK, BLOCK), "none", stroke=DIM, width=1, copies=GHOSTS)
group("landing", box(-14, -22, 28, 28), "none", stroke=LIGHT, width=1, copies=2 * GHOSTS)
group("trail", box(-BLOCK / 2, -BLOCK, BLOCK, BLOCK), LIGHT, copies=GHOSTS)
panel.note("What flies: a solid block, a hollow one, a spark, a torn one or a small Clawd a place.")
group("solid", box(-BLOCK / 2, -BLOCK, BLOCK, BLOCK), LIGHT, copies=PLACES)
group("hollow", box(-BLOCK / 2, -BLOCK, BLOCK, BLOCK), "none", stroke=LIGHT, width=3, copies=PLACES)
group("spark", box(0, -4, 6, 4), LIGHT, copies=PLACES)
group("streak", box(-8, -9, 46, 7), LIGHT, copies=PLACES)
# The small Clawd is one outline: a slit a quarter of a pixel wide, which its own edge covers, leads to each eye.
q = SMALL
small = outline([(-6 * q, -10 * q, 12 * q, 8 * q), (-8 * q, -7 * q, 16 * q, 2 * q)] + [(-6 * q + leg * q, -2 * q, q, 2 * q) for leg in (1, 3, 8, 10)], q)
for left in (3 * q, -4 * q):        # the eyes, the right one first: small's top edge runs from left to right
    spot = small.index((6 * q, -10 * q)) if left > 0 else small.index((3 * q + q / 2 - 0.125, -10 * q))
    x = left + q / 2
    small[spot:spot] = [(x - 0.125, -10 * q), (x - 0.125, -8 * q), (left, -8 * q), (left, -6 * q), (left + q, -6 * q), (left + q, -8 * q),
                        (x + 0.125, -8 * q), (x + 0.125, -10 * q)]
group("small", small, CLAWD, copies=PLACES)
panel.note("The jet.")
at["bar"] = count
for i in range(BARS):
    half = 5 + 2 * i
    panel.node(count, box(0, -half, 6, 2 * half), (0, 0), LIGHT, hidden=True)
    count += 1

panel.note("The big Clawd torn: its shape with the mouth open in bands of one unit, a pale copy behind.")
ROWS = [[(8, 4)], [(4, 8)], [(0, 12)], [(0, 12)], [(0, 8)], [(0, 4)], [(-2, 14)], [(-1, 13)], [(0, 12)], None]
bands = [units([(x, y - 2, w, 1) for x, w in row]) if row else units([(0, 7, 12, 1)] + [(leg, 8, 1, 2) for leg in (1, 3, 8, 10)])
         for y, row in enumerate(ROWS)]
for name, fill in (("shade", LIGHT), ("band", CLAWD)):
    at[name] = count
    for points in bands:
        panel.node(count, points, (0, 0), fill, hidden=True)
        count += 1

panel.note("The big Clawd whole: body, tail, tongue, the two pieces of its jaw.")
group("body", units([(0, 0, 4, 4), (0, 4, 12, 4)] + [(leg, 8, 1, 2) for leg in (1, 3, 8, 10)]), CLAWD)
group("tail", units([(-2, 2, 1, 3), (-1, 4, 1, 2)]), CLAWD)
group("tongue", box(LEFT + 4 * S, TOP + 4 * S, 8 * S, 8), MID)
group("jaw", units([(4, 0, 4, 4)]), CLAWD)
group("nose", units([(8, 0, 4, 4)]), CLAWD)
panel.note("Its eyes: bolts while sound comes in, else shut. The back one, then the front one.")
h = S / 2
for name, shape in (("bolt", [(h, -h, h, h), (0, 0, S, h), (-h, h, 2 * S, h), (0, S, S, h), (-h, S + h, S, h)]), ("shut", [(-h, S, 2 * S, h)])):
    at[name] = count
    for x in (LEFT + 2.5 * S, LEFT + 9 * S):
        panel.node(count, outline([(x + a, TOP + S + b, c, d) for a, b, c, d in shape], h), (0, 0), BOLT if name == "bolt" else BLACK, hidden=True)
        count += 1

# Shades: a colour and how wide its line is. The thin ones paint what is solid.
shades = [("orange", CLAWD, 0.5), ("white", WHITE, 0.5), ("light", LIGHT, 0.5), ("grey", MID, 0.5), ("dark", FAINT, 0.5), ("middle", GREY, 0.5),
          ("line_orange", CLAWD, 2), ("line_white", WHITE, 2), ("line_light", LIGHT, 2), ("line_grey", MID, 2), ("line_dark", FAINT, 2), ("line_middle", GREY, 2),
          ("fine_light", LIGHT, 1), ("fine_grey", MID, 1), ("fine_dark", FAINT, 1)]
panel.palette([(colour, width) for _, colour, width in shades])
assert len(panel.nodes) == count
(ROOT / "panel.svg.fragment").write_text(panel.text())

nodes = ", ".join(f"{name} = {number}" for name, number in at.items())
inks = ", ".join(f"{name} = {number}" for number, (name, _, _) in enumerate(shades))
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace spew {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned {nodes};
const unsigned node_count = {count}, palette_count = {len(shades)};
const unsigned place_count = {PLACES}, ghost_count = {GHOSTS}, frame_count = {FRAMES}, bar_count = {BARS}, puff_count = {PUFFS}, band_count = {BANDS};

// Shades: the thin ones paint what is solid, the line ones what is hollow.
const unsigned {inks};

// Places and sizes, px.
const i32 wide = {W}, top = {SCENE_TOP}, bottom = {SCENE_BOTTOM}, mouth = {MOUTH}, clawd = {S}, block = 8;
}}
}}
""")
print(f"{count} nodes, {floor_dots} floor dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
