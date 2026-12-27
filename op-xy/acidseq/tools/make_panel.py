#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the same
places and numbers for display.cpp), and copies the generator op-1/common/acidgen.h here, as a machine
folder must build on its own. Run it after changing a number here or that file, and commit all:

    python3 tools/make_panel.py

The picture: the pattern of the chosen key close up, as a level that goes past Clawd. Every
step is a platform, higher for a higher note, wider for a longer note, white for an accent,
on dashed stilts, and joined to the next by a stair where it slides; a rest is water, and a
dashed post stands where the loop begins. Behind it, still: a skyline in halftone dots and stars. Clawd
hops from platform to platform in one place while the line plays. Above the level a map shows
the whole loop, up to 64 steps, with the step playing marked in orange. The header is the
page's own: four names over four values that follow what the encoders do right now (make,
play, either Shift row, or the edit view).
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, outline  # noqa: E402
from clawd_art import clawd  # noqa: E402

STEPS = 64
SLOTS = 14                        # steps of the level on the screen at once
PITCH, HOME = 38, 166             # a step's width; where the step that plays begins
WIDTHS = (12, 20, 30)             # a short, a half and a long note's platform
THICK = 6
FLOOR = 198                       # rests and the ground
LOW, SPREAD = 188, 74             # the line's lowest note, and how far above it the highest may be
MAP_X, MAP_WIDE = 16, 448
MAP_LOW, MAP_SPREAD, MAP_FLOOR = 62, 16, 68
S = 3                             # one Clawd unit, px
NIGHT = "#161616"
DASH = 8                          # the stilts and the post are cut into dashes this far apart

# Node numbers.
MAP = 0                           # one a step
MARK = MAP + STEPS                # a line in the map before steps 17, 33 and 49
HERE = MARK + 3                   # the map's mark under Clawd's step
PLATFORM = HERE + 1               # three a slot: short, half, long
LINK = PLATFORM + 3 * SLOTS       # one a slot: the stair of a slide
POST = LINK + SLOTS               # one a slot: where the loop begins
STILTS = POST + SLOTS             # one a slot: what holds a platform up
WATER = STILTS + SLOTS            # one a slot: a rest
CURSOR = WATER + SLOTS
BODY = CURSOR + 1                 # the body, two open eyes, two shut
NODES = BODY + 5
# Text slots: four names, four values, the line at the bottom.
TEXTS = 9

GENERATOR = ROOT.parents[1] / "op-1" / "common" / "acidgen.h"
if GENERATOR.is_file():            # not in a download of this machine alone
    shutil.copyfile(GENERATOR, ROOT / "acidgen.h")
panel = Panel("acidseq")
p = panel.prefix
panel.note("The page's own header: a black cover over the stock one, four names and four values.")
panel.still(box(0, 0, 480, 38), BLACK)
for col in range(4):
    panel.out.append(f'<text id="{p}_text_{col}" transform="matrix(1 0 0 1 {5 + 120 * col} 12)" fill="{GREY}" '
                     f'font-family="UniversNextPro-Light" font-size="10px">-</text>')
for col in range(4):
    panel.out.append(f'<text id="{p}_text_{4 + col}" transform="matrix(1 0 0 1 {5 + 120 * col} 31)" fill="{WHITE}" '
                     f'font-family="UniversNextPro-Light" font-size="17.4px">-</text>')

panel.note("The map's ground.")
panel.still(box(MAP_X - 4, 42, MAP_WIDE + 8, 29), NIGHT)
panel.note("The map: a dash a step, a line before steps 17, 33 and 49, and the mark under Clawd's step.")
for i in range(STEPS):
    panel.node(MAP + i, box(0, 0, 5, 2), (0, 0), MID, hidden=True)
for i in range(3):
    panel.node(MARK + i, box(0, 0, 1, 22), (0, 0), FAINT, hidden=True)
panel.node(HERE, box(0, 0, 6, 2), (0, 0), CLAWD, hidden=True)

def scatter(a, b):
    """0 to 255, always the same for the same two numbers (as in the OP-1 Field's clawd.h)."""
    h = (a * 374761393 + b * 668265263) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return (h ^ (h >> 16)) >> 24


panel.note("Night: blocks of flats in halftone dots. Black bars cut each column into its dots; a few windows are lit.")
lit = []
for x in range(4, 480, 8):
    block, across = divmod(x + 12, 32)
    top = 183 - scatter(block, 21) * 9 // 256 * 8
    if across < 6 or top > 191:
        continue
    panel.still(box(x - 1, top, 2, 193 - top), DIM)
    lit += [(x, y) for y in range(top + 1, 193, 8) if scatter(block * 9 + across // 8, y) < 24]
for y in range(113, 192, 8):
    panel.still(box(0, y, 480, 6), BLACK)
for x, y in lit:
    panel.still(box(x - 1, y - 1, 3, 3), MID)
panel.note("Where the loop begins, and the stilts: long enough for the highest platform.")
for i in range(SLOTS):
    panel.node(POST + i, box(0, 0, 1, FLOOR - 80), (0, 0), MID, hidden=True)
reach = SPREAD + FLOOR - LOW
for i in range(SLOTS):
    panel.node(STILTS + i, outline([(0, 0, 10, 2), (0, 2, 2, reach - 2), (8, 2, 2, reach - 2)], 2), (0, 0), MID, hidden=True)
panel.note("Black bars cut them into dashes, and a black ground hides what reaches below it.")
for y in range(82, FLOOR, DASH):
    panel.still(box(0, y, 480, 4), BLACK)
panel.still(box(0, FLOOR, 480, 220 - FLOOR), BLACK)
panel.still(box(MAP_X, FLOOR, MAP_WIDE, 1), FAINT)
panel.out.append(f'<text id="{p}_text_8" transform="matrix(1 0 0 1 5 214)" fill="{MID}" '
                 f'font-family="UniversNextPro-Light" font-size="10px">-</text>')


panel.note("Stars.")
for i in range(26):
    x, y = 6 + scatter(i, 11) * 78 // 256 * 6, 78 + scatter(i, 12) * 8 // 256 * 8
    if i % 3 == 0:
        panel.still(outline([(x + 2, y, 1, 5), (x, y + 2, 5, 1)], 1), DIM)
    else:
        panel.still(box(x + 2, y + 2, 1, 1), MID)

panel.note("The name in the pixel letters of the OP-1 screens, and a note.")
LETTERS = {"l": (6, 4, 4, 4, 4, 4, 14), "w": (0, 0, 17, 17, 21, 21, 10), "a": (0, 0, 14, 16, 30, 17, 30), "c": (0, 0, 14, 1, 1, 17, 14), "i": (4, 0, 6, 4, 4, 4, 14), "d": (16, 16, 22, 25, 17, 17, 30), "s": (0, 0, 14, 1, 14, 16, 15), "e": (0, 0, 14, 17, 31, 1, 14), "q": (0, 0, 22, 25, 30, 16, 16)}   # rows, the left pixel lowest
TITLE = "clawd acid seq"
x = 480 - 10 - 12 * len(TITLE)
for name in TITLE:
    rows = LETTERS.get(name, ())
    for column in range(5):
        run = 0
        for row in range(len(rows) + 1):
            if row < len(rows) and rows[row] >> column & 1:
                run += 1
            elif run:
                panel.still(box(x + 2 * column, 202 + 2 * (row - run), 2, 2 * run), LIGHT)
                run = 0
    x += 12
x -= 12 * len(TITLE) + 16
panel.still(outline([(x, 204, 6, 2), (x, 206, 2, 8), (x - 4, 211, 4, 4)], 1), CLAWD)

panel.note("Platforms: three widths a slot, only one of them shown.")
for i in range(SLOTS):
    for g, w in enumerate(WIDTHS):
        panel.node(PLATFORM + 3 * i + g, box(0, 0, w, THICK), (0, 0), GREY, hidden=True)
panel.note("Slides: a stair from a step to the next.")
for i in range(SLOTS):
    panel.node(LINK + i, box(0, 0, PITCH - WIDTHS[2], THICK), (0, 0), GREY, hidden=True)
panel.note("Water: ~-~ for a rest.")
for i in range(SLOTS):
    panel.node(WATER + i, outline([(0, 2, 4, 2), (2, 0, 6, 2), (6, 2, 10, 2), (14, 0, 6, 2), (18, 2, 4, 2)], 2),
               (0, 0), DIM, hidden=True)
panel.note("The edit view's cursor.")
panel.node(CURSOR, box(0, 0, PITCH - 2, 2), (0, 0), CLAWD, hidden=True)

panel.note("Clawd: the body with its legs, then the eyes. All share the pivot at the feet.")
assert clawd(panel, BODY, (0, 0), S) == NODES

palette = [(GREY, 0.5), (WHITE, 0.5), (MID, 0.5), (CLAWD, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace acidseq {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned map = {MAP}, mark = {MARK}, here = {HERE}, platform = {PLATFORM}, link = {LINK}, post = {POST}, stilts = {STILTS}, water = {WATER}, cursor = {CURSOR};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3};
const unsigned node_count = {NODES}, text_count = {TEXTS}, palette_count = {len(palette)};
// Palette: a plain step, an accent, a step of the map that is not in the picture, Clawd's orange.
const unsigned shade_plain = 0, shade_accent = 1, shade_far = 2, shade_orange = 3;

// Places, px.
const i32 slots = {SLOTS}, pitch = {PITCH}, home_x = {HOME}, long_width = {WIDTHS[2]}, thick = {THICK};
const i32 floor_y = {FLOOR}, low_y = {LOW}, spread = {SPREAD}, post_y = 80;
const i32 map_x = {MAP_X}, map_wide = {MAP_WIDE}, map_low = {MAP_LOW}, map_spread = {MAP_SPREAD}, map_floor = {MAP_FLOOR};
const i32 name_y = 12, value_y = 31, line_y = 214, text_x = 5, text_step = 120;
}}
}}
""")
print(f"{NODES} nodes, {TEXTS} texts, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
