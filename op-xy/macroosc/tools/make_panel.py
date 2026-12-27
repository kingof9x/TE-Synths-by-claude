#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp). Run it after changing a number here, and
commit both files:

    python3 tools/make_panel.py

The picture: braids, literally. Clawd stands in the middle with a braid of three
strands running out each side to a bow. The strands are six outlines display.cpp
reshapes; Clawd and the eyes are nodes; hills, stars, ties and bows are still.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, CLAWD, Panel, box, dots, fmt, outline, turns, two_page_header  # noqa: E402

CX, TOP = 240, 100                # the screen's middle, and the top of Clawd's body
S = 6                             # one Clawd unit, px
FEET = (CX, TOP + 8 * S)          # the bottom of the body: the pivot Clawd's parts share
CY = TOP + 18                     # the braids' height
REACH, LENGTH = 40, 168           # where a braid starts from the middle, and how long it is, px
SAMPLES = 20                      # points along each edge of a strand
HALF, WEIGHT = 0.5, 2.25          # a strand is a thin closed outline with a heavy line: a reshaped outline can't be filled.
                                  # Half its height and its line weight as drawn; the screen draws it twice the size

# Node numbers: the six strands are the frame's paths, so they come first.
STRAND, HEADER = 0, 6
BODY_NODE = HEADER + 8
EYE_OPEN, EYE_SHUT, EYE_HAPPY = BODY_NODE + 1, BODY_NODE + 3, BODY_NODE + 5
NODES = EYE_HAPPY + 2
NAME_TEXT, NAME_SIZE, NAME_Y = 16, 36, 82

panel = Panel("macroosc")
two_page_header(panel, HEADER)
panel.out.append(f'<text id="macroosc_text_{NAME_TEXT}" transform="matrix(1 0 0 1 {CX - 40} {NAME_Y})" fill="{WHITE}" '
                 f'font-family="UniversNextPro-Light" font-size="{NAME_SIZE}px">csaw</text>')

panel.note("Hills: still halftone dots.")


def hills(x, h, w, o):
    return h * (0.55 + 0.3 * turns(x / w + o) + 0.15 * turns(x / w * 2.7 + o * 3))


def ground(x, y):
    a, b = 218 - hills(x, 52, 230, 0.1), 218 - hills(x, 30, 140, 0.55)
    return 0.75 if y > b else 0.3 if y > a else 0


hill_dots = dots(panel, 166, 220, ground)
panel.note("Stars.")
stars = 0
for i in range(40):
    x, y = 12 + ((i * 53 + 7) % 76) * 6, 46 + ((i * 29 + 3) % 9) * 8
    if abs(x - CX) > 96 and y < 100:
        panel.still(box(x, y, 2, 2), DIM)
        stars += 1
panel.note("The ground under Clawd.")
panel.still(box(CX - 54, TOP + 10 * S + 2, 108, 2), DIM)

# --- The strands: the darkest at the back -----------------------------------------
panel.note("Braids: three strands a side, reshaped by display.cpp. Drawn at half size, scaled by two.")
shades = (MID, LIGHT, WHITE)
for side in range(2):
    sign = -1 if side == 0 else 1
    for i in range(3):
        xs = [sign * (k * (LENGTH / 2) / (SAMPLES - 1) - LENGTH / 4) for k in range(SAMPLES)]
        flat = [(x, -HALF) for x in xs] + [(x, HALF) for x in reversed(xs)]
        origin = (CX + sign * (REACH + LENGTH / 2), CY)
        panel.node(STRAND + side * 3 + i, [(x + origin[0], y + origin[1]) for x, y in flat], origin, "none", shades[i], WEIGHT)

panel.note("Ties and bows.")
for sign in (-1, 1):
    panel.still(box(CX + sign * 39 - 3, CY - 12, 6, 24), WHITE)
    x, y = CX + sign * (REACH + LENGTH + 6), CY + 8
    panel.still(outline([(x - 3, y - 4.5, 6, 9), (x - 15, y - 9, 9, 18), (x + 6, y - 9, 9, 18), (x - 6, y - 3, 12, 6)], 1.5), WHITE)
    panel.still(box(x - 1.5, y - 1.5, 3, 3), BLACK)

# --- Clawd -----------------------------------------------------------------------
panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
bx, by = CX - 6 * S, TOP
for q in (1, 3, 8, 10):
    panel.still(box(bx + q * S, by + 6 * S, S, 4 * S), CLAWD)
panel.note("Clawd: the body, then the eyes (open, shut, happy). All share the pivot at the body's feet.")
body = [(bx, by, 12 * S, 8 * S), (bx - 4 * S, by + 6 * S, 4 * S, S), (bx + 12 * S, by + 6 * S, 4 * S, S)]
panel.node(BODY_NODE, outline(body), FEET, CLAWD)
for k, q in enumerate((2, 9)):
    ex, ey = bx + q * S, by + 2 * S
    panel.node(EYE_OPEN + k, box(ex, ey, S, 2 * S), FEET, BLACK)
    panel.node(EYE_SHUT + k, box(ex - 3, ey + S, 2 * S, 3), FEET, BLACK, hidden=True)
    panel.node(EYE_HAPPY + k, outline([(ex - 6, ey + 3, 6, 3), (ex + 6, ey + 3, 6, 3), (ex - 3, ey + 6, 12, 3)]), FEET, BLACK, hidden=True)

panel.palette([(BLACK, 0.5)])
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.

namespace macroosc {{
namespace screen {{
// Node numbers, as the artwork names them. The strands are also the frame's paths.
const unsigned strand = {STRAND}, header = {HEADER}, body = {BODY_NODE};
const unsigned eye_open = {EYE_OPEN}, eye_shut = {EYE_SHUT}, eye_happy = {EYE_HAPPY};
const unsigned node_count = {NODES}, name_text = {NAME_TEXT};
// Places, px.
const int centre_x = {CX}, feet_y = {FEET[1]}, braid_y = {CY}, braid_reach = {REACH}, braid_length = {LENGTH};
const int name_y = {NAME_Y}, name_size = {NAME_SIZE};
const unsigned samples = {SAMPLES};
// A strand's half thickness, Q10 of the half-size px it is drawn in.
const int strand_half = {round(HALF * 1024)};
}}
}}
""")
print(f"{NODES} nodes, {hill_dots} hill dots, {stars} stars, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
