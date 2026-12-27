#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp). Run it after changing a number here, and
commit both files:

    python3 tools/make_panel.py

The picture: Clawd stands in the water under an acid smiley umbrella. Clouds, water
marks and the umbrella are still artwork. Rain drops, the notes' rings, Clawd, the
eyes and the lightning are nodes that display.cpp moves.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, MID, DIM, CLAWD, Panel, box, dots, fmt, outline, ribbon, turns, two_page_header  # noqa: E402

CX, WATER = 240, 178              # the screen's middle, and the water line Clawd stands on
S = 6                             # one Clawd unit, px: the body is 12 x 8 of them
FEET = (CX, WATER - 2 * S)        # the bottom of the body: the pivot Clawd's parts share
UX, UY = CX + 3, FEET[1] - 8 * S - 15   # the umbrella: the middle of its rim
RINGS, RING_PARTS = 6, 4          # notes kept on the water, and rings each can carry
DROPS, ROWS, ROW_STEP = 28, 26, 8  # rain drops, the rows a drop falls through (17 on screen), px a row
RAIN_TOP = 46
RING_RX, RING_RY = 48, 12         # a ring as drawn, px: the screen scales it up to twice this

# Node numbers.
HEADER, RING, RAIN = 0, 8, 8 + RINGS * RING_PARTS
BODY_NODE = RAIN + DROPS
EYE_OPEN, EYE_SHUT, EYE_BOLT, LIGHTNING = BODY_NODE + 1, BODY_NODE + 3, BODY_NODE + 5, BODY_NODE + 7
NODES = LIGHTNING + 1

panel = Panel("acidrain")
two_page_header(panel, HEADER)

# --- Still scenery ---------------------------------------------------------------
panel.note("Clouds: still halftone dots, clear of the umbrella.")


def cloud(x, y):
    b = 20 * (0.6 + 0.5 * turns(x / 210) + 0.35 * turns(x / 83 + 0.3) + 0.15 * turns(x / 37))
    return max(0.0, min(1.0, (b - (y - 44)) / 22)) * 0.8


cloud_dots = dots(panel, 44, 76, cloud, skip=lambda x, y: abs(x - UX) < 66)
panel.note("Water marks.")
marks = 0
for r in range(4):
    for c in range(78):
        w = turns(c * 0.05 + r * 0.3) + turns(c * 0.13 + r * 0.7)
        x, y = 6 + c * 6, WATER + 4 + r * 10
        if w > 0.9 and c % 2 == 0 and not (abs(x - CX) < 48 and r == 0):
            panel.still(box(x, y, 6 if w > 1.3 else 3, 2), DIM)
            marks += 1

# --- The notes' rings: stepped ovals, drawn under everything that stands in the water ---
panel.note("Rings: one stepped oval each, scaled by display.cpp.")
ring_boxes = []
for j in range(-RING_RY // 3, RING_RY // 3):
    y = (j + 0.5) * 3
    half = math.floor(RING_RX * math.sqrt(max(0.0, 1 - (y / RING_RY) ** 2)) / 3) * 3
    if half:
        ring_boxes.append((-half, j * 3, 2 * half, 3))
ring = outline(ring_boxes)
for i in range(RINGS * RING_PARTS):
    panel.node(RING + i, ring, (0, 0), "none", LIGHT, 1.5, hidden=True)

# --- Rain: one short upright stroke each; display.cpp leans it with env mod ---
panel.note("Rain drops.")
drop = [(-0.75, -3.5), (0.75, -3.5), (0.75, 3.5), (-0.75, 3.5)]
for i in range(DROPS):
    panel.node(RAIN + i, drop, (0, 0), MID, hidden=True)

# --- The umbrella: still, so Clawd can bob under it ---
panel.note("The acid smiley umbrella.")
dome = []
for y in range(0, 30, 3):
    w = math.floor(math.sqrt(1 - ((30 - y - 1.5) / 30) ** 2) * 57 / 3) * 3
    dome.append((UX - w, UY - 30 + y, 2 * w, 3))
dome += [(UX - 54 + i * 24, UY, 12, 3) for i in range(5)]   # the scalloped rim
panel.still(outline(dome), WHITE)
panel.still(box(UX - 1.5, UY - 36, 3, 6), LIGHT)             # the tip
for ex in (-12, 6):
    panel.still(box(UX + ex, UY - 24, 6, 9), BLACK)
smile = [(-21, -15), (-18, -12), (-15, -9), (-12, -6), (-6, -6), (0, -6), (6, -6), (12, -9), (15, -12), (18, -15)]
panel.still(outline([(UX + a, UY + b, 6 if -12 <= a < 12 else 3, 6 if abs(a + 1.5) > 12 else 3) for a, b in smile], 1.5), BLACK)
HX = CX + 42                                                  # the handle, down to Clawd's hand
panel.still(outline([(HX, UY + 3, 3, FEET[1] - 4 * S - UY)]), LIGHT)

# --- Clawd -----------------------------------------------------------------------
panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
bx, by = FEET[0] - 6 * S, FEET[1] - 8 * S
for q in (1, 3, 8, 10):
    panel.still(box(bx + q * S, by + 6 * S, S, 4 * S), CLAWD)
panel.note("Clawd: the body, then the eyes (open, shut, bolts). All share the pivot at the body's feet.")
body = [(bx, by, 12 * S, 8 * S), (bx - 2 * S, by + 4 * S, 2 * S, 2 * S), (bx + 12 * S, by + 4 * S, 2 * S, 2 * S)]
panel.node(BODY_NODE, outline(body), FEET, CLAWD)
for k, q in enumerate((2, 9)):
    ex, ey = bx + q * S, by + 2 * S
    panel.node(EYE_OPEN + k, box(ex, ey, S, 2 * S), FEET, BLACK)
    panel.node(EYE_SHUT + k, box(ex - 3, ey + S, 2 * S, 3), FEET, BLACK, hidden=True)
    bolt = [(ex + 3, ey - 3, 3, 3), (ex, ey, 6, 3), (ex - 3, ey + 3, 12, 3), (ex, ey + 6, 6, 3), (ex, ey + 9, 3, 3)]
    panel.node(EYE_BOLT + k, outline(bolt), FEET, WHITE, hidden=True)
panel.note("The wake at Clawd's feet.")
for i in range(6):
    panel.still(box(CX - 39 + i * 14, WATER + 1, 8, 2), LIGHT)

# --- Lightning: one zigzag stroke, shown left or right of Clawd on an accent ---
panel.note("Lightning.")
zig, x, y = [(0, -60)], 0, -60
for i in range(5):
    x, y = x + (14 if i % 2 else -12), y + 24
    zig.append((x, y))
panel.node(LIGHTNING, ribbon(zig, 1.5), (0, 0), WHITE, hidden=True)

# Shades: fills with a hairline, then the rings' heavier strokes.
palette = [(BLACK, 0.5), (WHITE, 0.5), (LIGHT, 0.5), (MID, 0.5), (DIM, 0.5), (WHITE, 2), (LIGHT, 1.5), (MID, 1.5), (DIM, 1.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

# --- display_tables.h ------------------------------------------------------------
rng_state = [12345]


def rnd():
    rng_state[0] = (rng_state[0] * 1103515245 + 12345) & 0x7fffffff
    return rng_state[0] / 0x7fffffff


columns = [6 + ((i * 37 + 11) % 78) * 6 for i in range(DROPS)]
periods = [round(1.024 * (55 + rnd() * 45)) for _ in range(DROPS)]   # Q10 s a row: 55 to 100 ms
starts = [int(rnd() * ROWS) for _ in range(DROPS)]
leans = [(round(1024 * math.cos(math.atan2(k, ROW_STEP))), round(1024 * math.sin(math.atan2(k, ROW_STEP)))) for k in range(9)]
exp2 = [round(16384 * 2 ** (i / 32)) for i in range(33)]
cut = lambda values: ", ".join(str(v) for v in values)
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/types.hpp>

namespace acidrain {{
namespace screen {{
using opxy::i32;
using opxy::u16;
using opxy::u8;

// Node numbers, as the artwork names them.
const unsigned header = {HEADER}, ring = {RING}, rain = {RAIN}, body = {BODY_NODE};
const unsigned eye_open = {EYE_OPEN}, eye_shut = {EYE_SHUT}, eye_bolt = {EYE_BOLT}, lightning = {LIGHTNING};
const unsigned node_count = {NODES}, palette_count = {len(palette)};
const unsigned ring_count = {RINGS}, ring_parts = {RING_PARTS}, drop_count = {DROPS};

// Places, px.
const i32 centre_x = {CX}, feet_y = {FEET[1]}, water_y = {WATER};
const i32 ring_y = {WATER + 14}, ring_radius = {RING_RX};   // where rings land, and a ring's radius as drawn
const i32 umbrella_left = {UX - 60}, umbrella_right = {UX + 60}, umbrella_top = {UY - 36};
const i32 rain_top = {RAIN_TOP}, row_step = {ROW_STEP}, rows = {ROWS}, rows_shown = {(WATER - 4 - RAIN_TOP) // ROW_STEP};

// Each drop: its column (px), how long it stays on a row (Q10 s) and the row it starts on.
const u16 drop_x[{DROPS}] = {{{cut(columns)}}};
const u8 drop_period[{DROPS}] = {{{cut(periods)}}};
const u8 drop_start[{DROPS}] = {{{cut(starts)}}};
// A drop's lean for 0..8 px sideways a row: the turn's cosine and sine, Q10.
const i32 lean_cos[9] = {{{cut(c for c, s in leans)}}};
const i32 lean_sin[9] = {{{cut(s for c, s in leans)}}};

// 2^(i / 32), Q14: for the captions.
const i32 exp2[33] = {{{cut(exp2)}}};
}}
}}
""")
print(f"{NODES} nodes, {cloud_dots} cloud dots, {marks} water marks, ring {len(ring)} points, "
      f"{(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
