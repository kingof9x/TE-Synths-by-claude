#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the same
places and numbers for display.cpp), and copies the generator op-1/common/acidgen.h here, as a machine
folder must build on its own. Run it after changing a number here or that file, and commit all:

    python3 tools/make_panel.py

The picture: the pattern of the chosen key close up, as a level that goes past Clawd. Every
step is a platform, higher for a higher note, wider for a longer note, white for an accent,
and joined to the next by a stair where it slides; a post stands where the loop begins. Clawd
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
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box  # noqa: E402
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

# Node numbers.
MAP = 0                           # one a step
MARK = MAP + STEPS                # a line in the map before steps 17, 33 and 49
HERE = MARK + 3                   # the map's mark under Clawd's step
PLATFORM = HERE + 1               # three a slot: short, half, long
LINK = PLATFORM + 3 * SLOTS       # one a slot: the stair of a slide
POST = LINK + SLOTS               # one a slot: where the loop begins
CURSOR = POST + SLOTS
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
panel.out.append(f'<text id="{p}_text_8" transform="matrix(1 0 0 1 5 214)" fill="{MID}" '
                 f'font-family="UniversNextPro-Light" font-size="10px">-</text>')

panel.note("The map's floor and the ground.")
panel.still(box(MAP_X, MAP_FLOOR, MAP_WIDE, 1), FAINT)
panel.still(box(MAP_X, FLOOR, MAP_WIDE, 1), FAINT)
panel.note("The map: a dash a step, a line before steps 17, 33 and 49, and the mark under Clawd's step.")
for i in range(STEPS):
    panel.node(MAP + i, box(0, 0, 5, 2), (0, 0), MID, hidden=True)
for i in range(3):
    panel.node(MARK + i, box(0, 0, 1, 22), (0, 0), FAINT, hidden=True)
panel.node(HERE, box(0, 0, 6, 2), (0, 0), CLAWD, hidden=True)

panel.note("Where the loop begins, behind its platforms.")
for i in range(SLOTS):
    panel.node(POST + i, box(0, 0, 1, FLOOR - 80), (0, 0), DIM, hidden=True)
panel.note("Platforms: three widths a slot, only one of them shown.")
for i in range(SLOTS):
    for g, w in enumerate(WIDTHS):
        panel.node(PLATFORM + 3 * i + g, box(0, 0, w, THICK), (0, 0), GREY, hidden=True)
panel.note("Slides: a stair from a step to the next.")
for i in range(SLOTS):
    panel.node(LINK + i, box(0, 0, PITCH - WIDTHS[2], THICK), (0, 0), GREY, hidden=True)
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
const unsigned map = {MAP}, mark = {MARK}, here = {HERE}, platform = {PLATFORM}, link = {LINK}, post = {POST}, cursor = {CURSOR};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3};
const unsigned node_count = {NODES}, text_count = {TEXTS}, palette_count = {len(palette)};
// Palette: a plain step, an accent, a step of the map that is not in the picture, Clawd's orange.
const unsigned shade_plain = 0, shade_accent = 1, shade_far = 2, shade_orange = 3;

// Places, px.
const i32 slots = {SLOTS}, pitch = {PITCH}, home_x = {HOME}, long_width = {WIDTHS[2]};
const i32 floor_y = {FLOOR}, low_y = {LOW}, spread = {SPREAD}, post_y = 80;
const i32 map_x = {MAP_X}, map_wide = {MAP_WIDE}, map_low = {MAP_LOW}, map_spread = {MAP_SPREAD}, map_floor = {MAP_FLOOR};
const i32 name_y = 12, value_y = 31, line_y = 214, text_x = 5, text_step = 120;
}}
}}
""")
print(f"{NODES} nodes, {TEXTS} texts, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
