#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp). Run it after changing a number here, and
commit both files:

    python3 tools/make_panel.py

The picture is after the art printed on the panel of the module the sound comes from, drawn anew and in the OP-XY's
greys: Clawd patched with dotted cables to two wheels, each a pair of paisleys curled round each other in a scalloped
edge (tools/paisley.py of the repository). The sheet of dots and dashes, the woven strip and the labels are still. A
wheel's parts are nodes that share its middle and turn together; the wave in each paisley and the two cables are
outlines display.cpp reshapes.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT.parent / "tools"), str(ROOT.parents[1] / "tools")]
from paisley import Wheel  # noqa: E402
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, outline, path_d, ribbon, turns, two_page_header  # noqa: E402

CX = 240                          # the screen's middle
S = 4                             # one Clawd unit, px
FLOOR = 204                       # where Clawd's feet stand
FEET = (CX, FLOOR - 2 * S)        # the bottom of the body: the pivot Clawd's parts share
R, MIDDLE = 66, (80, 115)         # a wheel's radius, and the left one's middle; the right one is its mirror image
SAMPLES = 40                      # points of a wave, and of a cable (there and back)
CABLE = SAMPLES // 2
CABLE_X = (MIDDLE[0] + 77, CX - 8 * S - 1)
HANG = (182, 140)                 # the middle the left cable is drawn about
STRIP = 212

# Node numbers: the frame's paths come first: a wave a paisley (left wheel, then right), then the two cables.
WAVE, CORD, HEADER = 0, 4, 6
RIGID = HEADER + 8                # each wheel: lace, then for each paisley its edge, ladder, beads, second wave and leaves
PARTS = 1 + 2 * 5
FLOWER = RIGID + 2 * PARTS        # one a paisley
LIGHT_NODE = FLOWER + 4           # one on each wheel's lace, one on each cable
BODY_NODE = LIGHT_NODE + 4
EYE_OPEN, EYE_SHUT, EYE_HAPPY = BODY_NODE + 1, BODY_NODE + 3, BODY_NODE + 5
NODES = EYE_HAPPY + 2

panel = Panel("macroosc")
two_page_header(panel, HEADER)

wheel = Wheel(R, 14)
wheel.head = SAMPLES + 1 - 2 * (wheel.steps + 1)
fine = Wheel(R, 22)
fine.head = 64 + 1 - 2 * (fine.steps + 1)


def place(point, side):
    """A point about a wheel's middle on the screen: side 0 is the left wheel, 1 its mirror image."""
    x, y = MIDDLE[0] + point[0], MIDDLE[1] + point[1]
    return (x, y) if side == 0 else (2 * CX - x, y)


def add(index, points, side, stroke, width):
    panel.node(index, [place(p, side) for p in points], place((0, 0), side), "none", stroke, width)


def half_turn(points):
    return [(-p[0], -p[1]) for p in points]


def loop(k, count, ripple=0.0):
    """A layer's outline in `count` points, every other one `ripple` px further out."""
    w = Wheel(R, 60)
    path, run = w.edge(k), [0.0]
    for a, b in zip(path, path[1:]):
        run.append(run[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    out, i = [], 0
    for n in range(count):
        at = run[-1] * n / (count - 1)
        while run[i + 1] < at - 1e-9:
            i += 1
        f = (at - run[i]) / (run[i + 1] - run[i])
        x, y, nx, ny = (path[i][j] + (path[i + 1][j] - path[i][j]) * f for j in range(4))
        side = ripple * (1 if n & 1 else -1)
        out.append((x + nx * side, y + ny * side))
    return out


def ladder(outer, inner, rungs):
    """A band of `rungs` steps between two layers, as one line that goes up one rung and down the next."""
    a, b, out = loop(outer, rungs), loop(inner, rungs), []
    for i in range(rungs):
        out += [a[i], b[i]] if i & 1 else [b[i], a[i]]
    return out


def leaves(first, step, most):
    """A sprig down the middle of the body: one closed line round its leaves."""
    left, right = [], []
    for i in range(most):
        z = first + i * step
        (x, y), q, w = fine.spine(z), z + math.pi / 2, fine.half(z)
        for reach, along in ((0.05, 0.1), (0.24, -0.16)):
            for e, side in ((-1, left), (1, right)):
                side.append((x + math.cos(q) * w * along - e * math.sin(q) * w * reach, y + math.sin(q) * w * along + e * math.cos(q) * w * reach))
    return left + right[::-1]


panel.note("The sheet behind: dots and dashes, thicker where two slow swells meet.")
marks = 0
for row in range(15):
    y = 47 + row * 11
    for column in range(41):
        x = 4 + column * 12 + (row & 1) * 6
        side = min(x + 2, 2 * CX - x - 2)
        if x > 476 or math.hypot(side - MIDDLE[0], y - MIDDLE[1]) < R * 1.13 + 6 or (side < 125 and 186 < y):
            continue
        v = 0.5 + 0.5 * turns(x / 190 + row / 9) * turns(row / 7 - x / 610)
        panel.still(box(x, y, 5 if v > 0.62 else 2, 1.5), DIM if v > 0.45 else FAINT)
        marks += 1
panel.note("The woven strip along the bottom: chevrons in from both sides, a knot at every ninth.")
panel.still(box(0, STRIP - 7, 480, 1), FAINT)
for q in range(26):
    for sign in (-1, 1):
        x, y = CX + sign * (12 + q * 9), STRIP
        if q % 9 == 4:
            panel.still(ribbon([(x - 3, y), (x, y - 3), (x + 3, y), (x, y + 3), (x - 2.6, y + 0.4)], 0.8), LIGHT)
        else:
            panel.still(ribbon([(x + sign * 2, y - 4), (x - sign * 2, y), (x + sign * 2, y + 4)], 0.7), MID if q % 3 else GREY)
panel.note("The two labels, in the pixel letters of the OP-1 screens.")
LETTERS = {"b": "10000 10000 10110 11001 10001 11001 10110", "c": "00000 00000 01110 10000 10000 10001 01110", "e": "00000 00000 01110 10001 11111 10000 01110",
           "i": "00100 00000 01100 00100 00100 00100 01110", "l": "01100 00100 00100 00100 00100 00100 01110", "m": "00000 00000 11010 10101 10101 10001 10001",
           "o": "00000 00000 01110 10001 10001 10001 01110", "r": "00000 00000 10110 11001 10000 10000 10000", "t": "01000 01000 11100 01000 01000 01001 00110"}
for side, word in enumerate(("timbre", "color")):
    left = place((0, 0), side)[0] - 3 * len(word)
    panel.still(box(left - 4, 192, 6 * len(word) + 7, 11), DIM)
    for i, letter in enumerate(word):
        for r, row in enumerate(LETTERS[letter].split()):
            for run in __import__("re").finditer("1+", row):
                panel.still(box(left + 6 * i + run.start(), 194 + r, len(run.group()), 1), WHITE)

panel.note("The cables to Clawd's hands, reshaped by display.cpp, under black bars that make dots of them.")


def cord(i, j=1):
    """A cable at rest: point i of CABLE, from the wheel to the hand."""
    f = i / (CABLE - 1)
    y0, y1 = MIDDLE[1] - 28 + 22 * j, FLOOR - 5 * S - 4 + 3 * j
    return CABLE_X[0] + (CABLE_X[1] - CABLE_X[0]) * f, y0 + (y1 - y0) * f * f * (3 - 2 * f) + 10 * (j - 0.5) * math.sin(f * math.pi)


for side in range(2):
    for j in (0, 2, 3):
        panel.still([(x, y) if side == 0 else (2 * CX - x, y) for x, y in ribbon([cord(i, j) for i in range(CABLE)], 0.8)], LIGHT if j == 2 else MID)
    flat = ribbon([cord(i) for i in range(CABLE)], 0.6)
    panel.node(CORD + side, [(x, y) if side == 0 else (2 * CX - x, y) for x, y in flat], HANG if side == 0 else (2 * CX - HANG[0], HANG[1]), "none", WHITE, 1.6)
for side in range(2):
    for i in range(11):
        x = CABLE_X[0] + 2 + i * 5
        panel.still(box(x if side == 0 else 2 * CX - x - 2, 66, 2, FLOOR - 66), BLACK)

wave = wheel.edge(0.5)
assert len(wave) == SAMPLES
petals = [(math.cos(a) * d, math.sin(a) * d) for i in range(24) for a, d in ((i / 24 * 2 * math.pi, (3.6, 8.2, 10, 8.2)[i % 4]),)]
for side in range(2):
    panel.note("A wheel: the scalloped edge, then for each paisley its edge, its ladder, its beads, the second wave and a sprig of leaves.")
    x, y = place((0, 0), side)
    ring = [(x + math.cos(i / 32 * 2 * math.pi) * R, y + math.sin(i / 32 * 2 * math.pi) * R) for i in range(32)]
    panel.out.append(f'<path d="{path_d(ring)}" fill="none" stroke="{MID}" stroke-width="1.2"/>')
    first = RIGID + side * PARTS
    add(first, wheel.lace(16, 4), side, GREY, 1)
    for e in range(2):
        turned = half_turn if e else list
        for k, (points, shade, width) in enumerate(((loop(0.98, 60), LIGHT, 1.3), (ladder(0.88, 0.78, 32), MID, 0.8), (loop(0.65, 64, 0.8), GREY, 1.1),
                                                    (loop(0.33, 40), MID, 1), (leaves(0.7, 0.27, 5), GREY, 0.9))):
            add(first + 1 + 5 * e + k, turned([p[:2] for p in points]), side, shade, width)
    panel.note("Its waves, reshaped by display.cpp, and the flowers in the paisleys' heads, which turn the other way.")
    for e in range(2):
        add(WAVE + 2 * side + e, (half_turn if e else list)([p[:2] for p in wave]), side, WHITE, 2)
    for e in range(2):
        x, y = place((half_turn if e else list)([wheel.spine(0)])[0], side)
        panel.node(FLOWER + 2 * side + e, [(x + p, y + q) for p, q in petals], (x, y), "none", LIGHT, 1.1)

panel.note("Lights that run round the lace and out along the cables when a note starts.")
for i in range(4):
    panel.node(LIGHT_NODE + i, box(-3, -3, 6, 6), (0, 0), WHITE, hidden=True)

# --- Clawd -----------------------------------------------------------------------
panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
bx, by, H = CX - 6 * S, FLOOR - 10 * S, S / 2
for q in (1, 3, 8, 10):
    panel.still(box(bx + q * S, by + 6 * S, S, 4 * S), CLAWD)
panel.note("Clawd: the body, then the eyes (open, shut, happy). All share the pivot at the body's feet.")
body = [(bx, by, 12 * S, 8 * S), (bx - 2 * S, by + 4 * S, 2 * S, 2 * S), (bx + 12 * S, by + 4 * S, 2 * S, 2 * S)]
panel.node(BODY_NODE, outline(body, H), FEET, CLAWD)
for k, q in enumerate((2, 9)):
    ex, ey = bx + q * S, by + 2 * S
    panel.node(EYE_OPEN + k, box(ex, ey, S, 2 * S), FEET, BLACK)
    panel.node(EYE_SHUT + k, box(ex - H, ey + S, 2 * S, H), FEET, BLACK, hidden=True)
    panel.node(EYE_HAPPY + k, outline([(ex - S, ey + H, S, H), (ex + S, ey + H, S, H), (ex - H, ey + S, 2 * S, H)], H), FEET, BLACK, hidden=True)


def pairs(points, scale):
    return ", ".join("{%d, %d}" % (round(p[0] * scale), round(p[1] * scale)) for p in points)


# The second wave's shades: color down it is gone, then it comes up through the greys.
shades = ((BLACK, 0.5), ("#4B4B4B", 1), ("#707070", 1), ("#9A9A9A", 1.1), (LIGHT, 1.2))
panel.palette(shades)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())
rim = [(math.cos(i / 32 * 2 * math.pi) * R * 1.1, math.sin(i / 32 * 2 * math.pi) * R * 1.1) for i in range(32)]

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace macroosc {{
namespace screen {{
// Node numbers, as the artwork names them. The waves (two a wheel) and the two cables are also the frame's paths.
const unsigned wave = {WAVE}, cord = {CORD}, header = {HEADER}, rigid = {RIGID}, parts = {PARTS}, flower = {FLOWER}, light = {LIGHT_NODE};
const unsigned body = {BODY_NODE}, eye_open = {EYE_OPEN}, eye_shut = {EYE_SHUT}, eye_happy = {EYE_HAPPY}, node_count = {NODES};
const unsigned second_part[2] = {{4, 9}}, shades = {len(shades)};     // the second waves among a wheel's parts, and theirs
// Places, px.
const int centre_x = {CX}, feet_y = {FEET[1]}, middle_x = {MIDDLE[0]}, middle_y = {MIDDLE[1]};
// The left wheel's first wave at rest about the wheel's middle, Q8 px, and outwards from it, one px long, Q8. The other
// paisley's is the same turned by half a turn.
const unsigned samples = {SAMPLES};
const opxy::i16 wave_at[samples][2] = {{{pairs(wave, 256)}}};
const opxy::i16 wave_out[samples][2] = {{{pairs([p[2:] for p in wave], 256)}}};
// The left cable at rest, from the wheel to Clawd's hand, Q4 px on the screen; the middle it is drawn about, px; its half thickness, Q10.
const unsigned cord_points = {CABLE};
const opxy::i16 cord_at[cord_points][2] = {{{pairs([cord(i) for i in range(CABLE)], 16)}}};
const int cord_half = 614, cord_x = {HANG[0]}, cord_y = {HANG[1]};
// The way of a light round the lace, about the left wheel's middle, px, and the heads the flowers sit in, Q4 px.
const signed char rim[32][2] = {{{pairs(rim, 1)}}};
const int heart_x = {round(wheel.spine(0)[0] * 16)}, heart_y = {round(wheel.spine(0)[1] * 16)};
}}
}}
""")
print(f"{NODES} nodes, {marks} marks, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
