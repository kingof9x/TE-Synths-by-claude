#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp). Run it after changing a number here, and
commit both files:

    python3 tools/make_panel.py

The picture is after the art printed on the panel of the module the sound comes from, drawn anew: Clawd between two
paisley ornaments (tools/paisley.py of the repository) with lace, beads and hatching. Ornaments, chevrons and the
sheet of dots and dashes are still. The wave inside each ornament is an outline display.cpp reshapes; the eyes round
the heart, the light on the lace, the ring of dashes and Clawd are nodes.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT.parent / "tools"), str(ROOT.parents[1] / "tools")]
from paisley import Paisley  # noqa: E402
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, outline, ribbon, turns, two_page_header  # noqa: E402

CX, TOP = 240, 100                # the screen's middle, and the top of Clawd's body
S = 6                             # one Clawd unit, px
FEET = (CX, TOP + 8 * S)          # the bottom of the body: the pivot Clawd's parts share
MIDDLE = (90, 128)                 # the left ornament's middle; the right one is its mirror image
TALL = 140                        # an ornament's height, px
SAMPLES = 32                      # points along each edge of a wave
HALF, WEIGHT, THIN = 0.5, 1.2, 0.7   # a wave is a thin closed outline with a heavy line: a reshaped outline can't be filled.
                                  # Half its height and its line weight as drawn; the screen draws it twice the size
SEEDS, LIGHTS, DASHES = 5, 3, 8   # eyes an ornament, lace lights an ornament, dashes in the ring

# Node numbers: the four waves are the frame's paths, so they come first.
WAVE, HEADER = 0, 4
BODY_NODE = HEADER + 8
EYE_OPEN, EYE_SHUT, EYE_HAPPY = BODY_NODE + 1, BODY_NODE + 3, BODY_NODE + 5
SEED = EYE_HAPPY + 2
LIGHT_NODE = SEED + 2 * SEEDS
DASH = LIGHT_NODE + 2 * LIGHTS
NODES = DASH + DASHES
NAME_TEXT, NAME_SIZE, NAME_Y = 16, 36, 82

panel = Panel("macroosc")
two_page_header(panel, HEADER)
panel.out.append(f'<text id="macroosc_text_{NAME_TEXT}" transform="matrix(1 0 0 1 {CX - 40} {NAME_Y})" fill="{WHITE}" '
                 f'font-family="UniversNextPro-Light" font-size="{NAME_SIZE}px">csaw</text>')

shape = Paisley(TALL)


def place(point, side):
    """A point about an ornament's middle on the screen: side 0 is the left ornament, 1 its mirror image."""
    x, y = MIDDLE[0] + point[0], MIDDLE[1] + point[1]
    return (x, y) if side == 0 else (2 * CX - x, y)


def line(k, half, pieces, fill, side):
    """A still line along the layer k, in ribbons of at most 64 points."""
    for i in range(pieces):
        run = [4 / 96 + 88 / 96 * (i + j / 24) / pieces for j in range(25)]
        panel.still([place(p, side) for p in ribbon([shape.at(a, k) for a in run], half)], fill)


def spot(point, size, fill, side):
    x, y = place(point, side)
    panel.still(box(round(x * 2) / 2 - size / 2, round(y * 2) / 2 - size / 2, size, size), fill)


panel.note("The sheet behind: dots and dashes, thicker where two slow swells meet.")
xs = [shape.at(i / 96, 1)[0] for i in range(4, 93)]
marks = 0
for row in range(15):
    y = 50 + row * 11
    for column in range(41):
        x = 4 + column * 12 + (row & 1) * 6
        side = min(x, 2 * CX - x)
        if x > 476 or MIDDLE[0] + min(xs) - 14 < side < MIDDLE[0] + max(xs) + 14 or (side > 150 and y < 92):
            continue
        v = 0.5 + 0.5 * turns(x / 190 + row / 9) * turns(row / 7 - x / 610)
        panel.still(box(x, y, 5 if v > 0.62 else 2, 1.5), DIM if v > 0.45 else FAINT)
        marks += 1
panel.note("The woven strip along the bottom: chevrons in from both sides, a knot at every ninth.")
for q in range(26):
    for sign in (-1, 1):
        x, y = CX + sign * (12 + q * 9), 213
        if q % 9 == 4:
            panel.still(ribbon([(x - 3, y), (x, y - 3), (x + 3, y), (x, y + 3), (x - 2.6, y + 0.4)], 0.8), LIGHT)
        else:
            panel.still(ribbon([(x + sign * 2, y - 4), (x - sign * 2, y), (x + sign * 2, y + 4)], 0.7), MID if q % 3 else GREY)

LACE = 25
lace_at = [shape.at(0.05 + 0.9 * (i + 1) / (LACE + 1), 1, 10) for i in range(LACE)]
for side in range(2):
    panel.note("An ornament: lace, edge, hatching, rim, two strings of beads and the heart.")
    for i, (x, y) in enumerate(lace_at):
        spot((x, y), 3, LIGHT, side)
        for k in range(6):
            spot((x + 5.6 * turns(k / 6 + 0.25), y + 5.6 * turns(k / 6)), 1.5, GREY, side)
    line(1.0, 1.3, 3, LIGHT, side)
    line(0.90, 0.6, 3, GREY, side)
    line(0.24, 0.6, 1, GREY, side)
    for i in range(48):
        a = 0.05 + 0.9 * i / 48
        panel.still([place(p, side) for p in ribbon([shape.at(a, 0.975), shape.at(a, 0.92)], 0.4)], MID)
    for i in range(30):
        spot(shape.at(0.07 + 0.86 * i / 30, 0.83), 2, GREY if i % 3 else WHITE, side)
        if i % 2:
            spot(shape.at(0.07 + 0.86 * i / 30, 0.57), 2, MID, side)

# --- The waves: the second one at the back ----------------------------------------
panel.note("The waves, reshaped by display.cpp. Drawn at half size, scaled by two.")
along = [4 / 96 + 88 / 96 * k / (SAMPLES - 1) for k in range(SAMPLES)]
wave_at, wave_out = [shape.at(a, 0.72) for a in along], [shape.normal(a, 0.72) for a in along]
for second in (1, 0):
    for side in range(2):
        flat = [place((x / 2 + s * nx * HALF, y / 2 + s * ny * HALF), side) for s, order in ((1, 1), (-1, -1))
                for (x, y), (nx, ny) in list(zip(wave_at, wave_out))[::order]]
        panel.node(WAVE + 2 * second + side, flat, place((0, 0), side), "none", GREY if second else WHITE, THIN if second else WEIGHT)

panel.note("Eyes round the heart: color opens more of them.")
seed_places = []
for side in range(2):
    for i in range(SEEDS):
        a = 0.2 + 0.62 * i / (SEEDS - 1)
        u, v = shape.at(a, 0.52), shape.at(a, 0.31)
        mx, my, lx, ly = (u[0] + v[0]) / 2, (u[1] + v[1]) / 2, (u[0] - v[0]) / 2, (u[1] - v[1]) / 2
        eye = [(mx + lx * turns(k / 12 + 0.25) - ly * 0.5 * turns(k / 12), my + ly * turns(k / 12 + 0.25) + lx * 0.5 * turns(k / 12)) for k in range(12)]
        middle = tuple(round(v) for v in place((mx, my), side))
        seed_places.append(middle)
        panel.node(SEED + side * SEEDS + i, [place(p, side) for p in eye], middle, "none", LIGHT, 1.2)

panel.note("A light that runs along the lace when a note starts.")
for i in range(2 * LIGHTS):
    panel.node(LIGHT_NODE + i, box(-3.5, -3.5, 7, 7), (0, 0), WHITE, hidden=True)
panel.note("Dashes that run out from Clawd as a ring.")
for i in range(DASHES):
    panel.node(DASH + i, box(-5, -1.5, 10, 3), (0, 0), LIGHT, hidden=True)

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

def pairs(points, scale):
    return ", ".join("{%d, %d}" % (round(x * scale), round(y * scale)) for x, y in points)


panel.palette([(BLACK, 0.5)])
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.

namespace macroosc {{
namespace screen {{
// Node numbers, as the artwork names them. The waves are also the frame's paths: left, right, then the second ones.
const unsigned wave = {WAVE}, header = {HEADER}, body = {BODY_NODE};
const unsigned eye_open = {EYE_OPEN}, eye_shut = {EYE_SHUT}, eye_happy = {EYE_HAPPY};
const unsigned seed = {SEED}, seeds = {SEEDS}, light = {LIGHT_NODE}, lights = {LIGHTS}, dash = {DASH}, dashes = {DASHES};
const unsigned node_count = {NODES}, name_text = {NAME_TEXT};
// Places, px.
const int centre_x = {CX}, feet_y = {FEET[1]}, middle_x = {MIDDLE[0]}, middle_y = {MIDDLE[1]};
const int name_y = {NAME_Y}, name_size = {NAME_SIZE};
// The left wave at rest about its ornament's middle, and outwards from it, one px long: Q10 of the half-size px it is drawn in.
const unsigned samples = {SAMPLES};
const int wave_at[samples][2] = {{{pairs(wave_at, 512)}}};
const int wave_out[samples][2] = {{{pairs(wave_out, 1024)}}};
// A wave's half thickness, Q10 of the same.
const int wave_half = {round(HALF * 1024)};
// The lace's rings about the left ornament's middle, px; the seeds' middles on the screen, px.
const unsigned lace = {LACE};
const signed char lace_at[lace][2] = {{{pairs(lace_at, 1)}}};
const short seed_at[2 * seeds][2] = {{{", ".join("{%d, %d}" % p for p in seed_places)}}};
}}
}}
""")
print(f"{NODES} nodes, {marks} marks, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
