#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: a canyon at night, all in halftone dots. Clawd stands on a pillar of rock
and shouts; the voice crosses to one wall, then the other, and the rock lights up where
it lands. The dots are flat shapes under a grid of black lines, so the walls can move
and light up without a node for every dot.
"""
import math
import pathlib
import random
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "tools"
sys.path.insert(0, str(TOOLS))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, outline, ribbon  # noqa: E402
from clawd_art import clawd, oval_boxes, still_legs  # noqa: E402

import fx_files  # noqa: E402
fx_files.refresh(ROOT)
random.seed(9)

S = 5                       # one Clawd unit, px
CX = 240
FEET = (CX, 184)            # Clawd's feet, on the pillar
TOP, FLOOR = 40, 220
NARROW, WIDE = 84, 180      # from the middle to a wall's edge at no spread and at full spread, px
STEP = 8                    # the grid: a dot of 6 px every 8
VOICE_Y = 152               # the middle of the voice
VOICES = 4                  # sounds whose voice shows, two arcs each
CALLS = 2                   # "hey"s that come back at a time

GLOW, CURTAIN, FAR, FARTHER, RIM = 0, 2, 4, 6, 8       # two each: the left wall's and the right wall's
ARC = 10
BODY = ARC + 2 * VOICES     # the body, two open eyes, two shut
MOUTH = BODY + 5
SHOUT = MOUTH + 1
CALL = SHOUT + 1
NODES = CALL + CALLS

panel = Panel("syncdelay")
edges = {}
for side in (-1, 1):
    rows, x = [], 0
    for y in range(TOP, FLOOR, 12):                    # the edge steps like rock, and leans out over the floor
        rows.append((y, 3 * round((random.uniform(-9, 9) + (y - 130) * -0.07 * 1) / 3)))
    edges[side] = rows


def wall(side, start, end):
    """The shape between two copies of the edge, `start` and `end` px in from it; `end` 0 wide steps are jagged anew."""
    out = [(side * -(start + dx), y) for y, dx in edges[side] for y in (y, y + 12)]
    back = [(side * -(end + dx * 0.5 + 6 * math.sin(y * 0.09 + end)), y) for y, dx in edges[side] for y in (y, y + 12)]
    points = [(round(px, 1), py) for px, py in out + back[::-1]]
    keep = []                                          # a corner that goes straight on is no corner
    for k, p in enumerate(points):
        a, b = points[k - 1], points[(k + 1) % len(points)]
        if (p[0] - a[0]) * (b[1] - p[1]) != (p[1] - a[1]) * (b[0] - p[0]) and p != a:
            keep.append(p)
    return keep


panel.note("The near walls' rock: blocks of grey, darker toward the sides.")
patches = 0
for side in (-1, 1):
    for c in range(21):
        dx = NARROW - 12 + c * STEP
        y = TOP
        while y < FLOOR:
            h = STEP * random.choice((2, 3, 4, 5, 6))
            h = min(h, FLOOR - y)
            k = random.uniform(0.6, 1.25) * (84 - max(0, c - 5) * 3.2)
            shade = "#" + f"{round(max(14, min(110, k))):02X}" * 3
            panel.still(box(CX + dx if side > 0 else CX - dx - STEP, y, STEP, h), shade)
            y += h
            patches += 1

at = {side: (CX + side * WIDE, 0) for side in (-1, 1)}
move = lambda points, side: [(x + at[side][0], y) for x, y in points]
panel.note("The light where the voice lands, behind the canyon's air: display.cpp lets it grow and fade.")
disc = outline([(x, y, w, h) for x, y, w, h in oval_boxes(42, 42, 6)], 6)
for k, side in enumerate((-1, 1)):
    panel.node(GLOW + k, [(x, y + VOICE_Y) for x, y in disc], (0, VOICE_Y), WHITE, hidden=True)
panel.note("The canyon's air, the two walls further back, and the near walls' lit edges. Spread moves them.")
for k, side in enumerate((-1, 1)):
    panel.node(CURTAIN + k, move(wall(side, 0, 130), side), at[side], BLACK)
for k, side in enumerate((-1, 1)):
    panel.node(FAR + k, move(wall(side, 1, 26), side), at[side], "#343434")
for k, side in enumerate((-1, 1)):
    panel.node(FARTHER + k, move(wall(side, 34, 50), side), at[side], "#1E1E1E")
for k, side in enumerate((-1, 1)):
    line = [(side * -dx, y) for y, dx in edges[side] for y in (y, y + 12)]
    rim = line + [(x + side * 5, y) for x, y in line[::-1]]
    rim = [p for i, p in enumerate(rim) if (p[0] - rim[i - 1][0]) * (rim[(i + 1) % len(rim)][1] - p[1]) != (p[1] - rim[i - 1][1]) * (rim[(i + 1) % len(rim)][0] - p[0])]
    panel.node(RIM + k, move(rim, side), at[side], GREY)
panel.note("The moon and the stars.")
panel.still(outline([(284 + x, 76 + y, w, h) for x, y, w, h in oval_boxes(24, 24, 4)], 4), LIGHT)
for x, y in ((216, 56), (200, 96), (248, 64), (232, 88), (264, 112), (192, 64)):
    panel.still(box(x + 1, y + 1, 6, 6), MID)
panel.note("The voice: arcs that cross to one wall and then the other.")
curve = [(-(h * h) * 0.9, h * 9.0) for h in range(-5, 6)]
arc = [(round(x, 2), round(y, 2)) for x, y in ribbon(curve, 3.5)]
for i in range(2 * VOICES):
    panel.node(ARC + i, arc, (0, 0), WHITE, hidden=True)
panel.note("The grid of black lines that cuts all of it into dots.")
for x in range(0, 480, STEP):
    panel.still(box(x, TOP, 2, FLOOR - TOP), BLACK)
for y in range(TOP, FLOOR, STEP):
    panel.still(box(0, y, 480, 2), BLACK)

panel.note("Mist on the floor, and the pillar.")
for x, y, w in ((20, 208, 30), (64, 214, 18), (110, 206, 24), (150, 213, 20), (304, 209, 26), (346, 214, 34), (400, 206, 22), (436, 213, 28)):
    panel.still(box(x, y, w, 2), MID)
for r in range(6):
    for c in range(9):
        x, y = CX - 45 + c * 10 + (r & 1) * 3, FEET[1] + r * 6
        panel.still(box(x, y, 8, 5 if y + 5 <= FLOOR else FLOOR - y), LIGHT if r == 0 else random.choice((GREY, DIM, DIM, FAINT)))
panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
still_legs(panel, FEET, S)
panel.note("Clawd: the body, the eyes and the shouting mouth. All share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S, legs=False) == MOUTH
panel.node(MOUTH, box(CX - 1.7 * S, FEET[1] - 5.4 * S, 3.4 * S, 2.4 * S), FEET, BLACK, hidden=True)

# Letters of 3 x 5 blocks, joined along the bottom by a hair so that a word is one outline.
LETTERS = {"H": "x.x x.x xxx x.x x.x", "E": "xxx x.. xxx x.. xxx", "Y": "x.x x.x xxx .x. .x.",
           "h": "x.. x.. xxx x.x x.x", "e": "xxx x.x xxx x.. xxx", "y": "x.x x.x xxx ..x xxx"}


def word(text, u=4):
    boxes, width = [], (4 * len(text) - 1) * u
    for i, letter in enumerate(text):
        for r, row in enumerate(LETTERS[letter].split()):
            boxes += [(i * 4 * u + c * u, r * u, u, u) for c, on in enumerate(row) if on == "x"]
        if i:
            low = 2.5 * u if text[i] in "Yy" else 4.5 * u
            boxes.append((i * 4 * u - u, low, u, 0.5))
    cells = [(x + a * 0.5, y + b * 0.5, 0.5, 0.5) for x, y, w, h in boxes for a in range(round(w * 2)) for b in range(round(h * 2))]
    if "e" in text:                                    # the e's eye, opened by a hair
        cut = 4 * u + 1.5 * u
        cells = [c for c in cells if not (c[0] == cut and c[1] < u)]
    return [(x - width / 2, y - 2.5 * u) for x, y in outline(cells, 0.5)]


panel.note("HEY, and what comes back.")
panel.node(SHOUT, word("HEY"), (0, 0), WHITE, hidden=True)
for i in range(CALLS):
    panel.node(CALL + i, word("hey"), (0, 0), WHITE, hidden=True)

# Shades: how loud a repeat still is, then the first one's light on the rock, and the edge at rest.
palette = [(WHITE, 0.5), (LIGHT, 0.5), (GREY, 0.5), (MID, 0.5), (DIM, 0.5), (FAINT, 0.5), (CLAWD, 0.5), (GREY, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace syncdelay {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them. The walls' parts are two each: the left wall's, then the right wall's.
const unsigned glow = {GLOW}, curtain = {CURTAIN}, rim = {RIM}, arc = {ARC}, body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3};
const unsigned mouth = {MOUTH}, shout = {SHOUT}, call = {CALL};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, voice_count = {VOICES}, call_count = {CALLS};
const unsigned shade_count = 6, shade_clawd = 6, shade_rest = 7;

// Places, px.
const i32 middle = {CX}, feet_x = {FEET[0]}, feet_y = {FEET[1]}, narrow = {NARROW}, wide = {WIDE}, voice_y = {VOICE_Y};
}}
}}
""")
print(f"{NODES} nodes, {patches} blocks of rock, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
