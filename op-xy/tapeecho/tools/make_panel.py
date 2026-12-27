#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: the tape has got out. The machine at the left whips it over to a heap of
coils that never lies still; Clawd stands on the heap and whirls a loop of it overhead.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "tools"
sys.path.insert(0, str(TOOLS))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, outline, ribbon  # noqa: E402
from clawd_art import clawd, oval_boxes  # noqa: E402
import fx_files  # noqa: E402
fx_files.refresh(ROOT)

S = 5                       # one Clawd unit, px
HEAP_X, GROUND = 304, 212   # the heap's middle and its lowest coil
ROWS, LIFT = 5, 17          # its coils at the most, and how much higher each lies
SPOOLS = ((44, 100), (102, 100))
SPOOL_R = 21
SLOT = (136, 132)           # where the tape comes out
FLIGHT = 152                # its flight, end to end, px
SOUNDS = 4                  # sounds on their way down the tape
SCRAPS = 4
EDGE = "#0E0E0E"
STEPS = 16                  # a path's steps in the tables

HAZE = 0
SPOOL = 1                   # the tape on each spool
SPOKE = 3
FLASH = 5                   # the meter and the slot light as a sound goes in
COIL = 7                    # five, in drawing order: two behind Clawd, then the rest
BODY = COIL + 2             # the body, two open eyes, two shut, the headphones
PHONES = BODY + 5
LOOP = PHONES + 1           # the loop overhead, and the glint that runs round it
FRONT = LOOP + 2            # the other three coils
TAPE = FRONT + 3            # the flight over
BULGE = TAPE + 1
SCRAP = BULGE + SOUNDS
NODES = SCRAP + SCRAPS
ROW_NODE = (FRONT + 2, COIL, COIL + 1, FRONT, FRONT + 1)      # the lowest coil lies in front of all

panel = Panel("tapeecho")
panel.note("The haze behind the heap, which thumps with each sound, and the machine's case, under a grid that makes dots of them.")
panel.still(outline([(HEAP_X + x, 128 + y, w, h) for x, y, w, h in oval_boxes(168, 84, 12)], 12), "#1A1A1A")
haze = outline([(x, y, w, h) for x, y, w, h in oval_boxes(108, 60, 6)], 6)
panel.node(HAZE, [(HEAP_X + x, 122 + y) for x, y in haze], (HEAP_X, 122), "#303030")
for y, h, shade in ((56, 16, "#8A8A8A"), (72, 24, "#6A6A6A"), (96, 32, "#545454"), (128, 32, "#404040")):
    panel.still(box(8, y, 128, h), shade)
for x in range(0, 480, 8):
    panel.still(box(x, 40, 3, 180), BLACK)
for y in range(40, 220, 8):
    panel.still(box(0, y, 480, 3), BLACK)
panel.note("The spools: what is wound on each, a black hub and its spokes, which turn while the tape sounds.")
disc = outline(oval_boxes(SPOOL_R, SPOOL_R), 3)
for k, (cx, cy) in enumerate(SPOOLS):
    panel.still(outline([(cx + x, cy + y, w, h) for x, y, w, h in oval_boxes(27, 27)], 3), GREY)
    panel.still(outline([(cx + x, cy + y, w, h) for x, y, w, h in oval_boxes(24, 24)], 3), BLACK)
    panel.node(SPOOL + k, [(cx + x, cy + y) for x, y in disc], (cx, cy), GREY)
    panel.still(outline([(cx + x, cy + y, w, h) for x, y, w, h in oval_boxes(9, 9)], 3), BLACK)
spokes = []
for k in range(3):                                          # three flat-ended spokes about a small middle
    a = k * 2 * math.pi / 3
    for r, turn in ((3, -1.05), (9, -0.17), (9, 0.17)):
        spokes.append((round(r * math.cos(a + turn), 2), round(r * math.sin(a + turn), 2)))
for k, (cx, cy) in enumerate(SPOOLS):
    panel.node(SPOKE + k, [(cx + x, cy + y) for x, y in spokes], (cx, cy), WHITE)
panel.note("The meter and the slot, and their lights.")
panel.still(box(26, 136, 94, 14), BLACK)
for i in range(9):
    panel.still(box(30 + i * 10, 139, 7, 8), FAINT)
panel.still(box(SLOT[0] - 4, SLOT[1] - 10, 10, 20), GREY)
panel.node(FLASH, outline([(30 + i * 10, 139, 7, 8) for i in range(7)] + [(30, 142.5, 67, 0.5)], 0.5), (0, 0), LIGHT, hidden=True)
panel.node(FLASH + 1, box(SLOT[0] - 4, SLOT[1] - 10, 10, 20), (0, 0), WHITE, hidden=True)


def coil(row):
    """A coil's middle line about (0, 0): loops along a bow that is lowest at its ends."""
    half, loops, ring = 158 - 19 * row, 4 if row < 2 else 3, 13 - row
    phase = row * 1.7

    def at(e):
        a = phase + e * 2 * math.pi * loops
        x = -half + 2 * half * e + math.cos(a) * ring * 2.1
        return x, (x / half) ** 2 * (10 + 3 * row) - ring * 0.6 + math.sin(a) * ring
    return at


def flight(e):
    return FLIGHT * e, -4 * e * (1 - e) * 44 + math.sin(e * 11) * 5 * e * (1 - e) * 4


def tape(at, half, count):
    return [(round(x, 2), round(y, 2)) for x, y in ribbon([at(i / (count - 1)) for i in range(count)], half)]


def add_coil(row):
    x, y = HEAP_X, GROUND - LIFT * row
    panel.node(ROW_NODE[row], [(px + x, py + y) for px, py in tape(coil(row), 3.2, 32)], (x, y), LIGHT, EDGE, 1.5)


panel.note("The coils behind Clawd.")
add_coil(1)
add_coil(2)
panel.note("Clawd: the body, the eyes and the headphones. All share the pivot at the feet, on top of the heap.")
FEET = (HEAP_X, GROUND - LIFT * 2)
assert clawd(panel, BODY, FEET, S) == PHONES
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(PHONES, outline([(bx - 5, by - 5, 12 * S + 10, 3), (bx - 5, by - 2, 3, 7), (bx + 12 * S + 2, by - 2, 3, 7),
                            (bx - 8, by + 5, 8, 13), (bx + 12 * S, by + 5, 8, 13)], 1), FEET, LIGHT)
panel.note("The loop overhead: a ring of tape, open by a hair so that it is one outline.")
ring = [(46 * math.cos(a), 8 * math.sin(a) + 2 * math.sin(2 * a + 0.6)) for a in (0.02 + i * (2 * math.pi - 0.04) / 30 for i in range(31))]
panel.node(LOOP, [(round(x, 2), round(y, 2)) for x, y in ribbon(ring, 1.7)], (0, 0), LIGHT, EDGE, 1, hidden=True)
panel.node(LOOP + 1, box(-4, -3, 8, 6), (0, 0), WHITE, hidden=True)
panel.note("The coils in front, and the tape's flight over.")
for row in (3, 4, 0):
    add_coil(row)
panel.node(TAPE, [(x + SLOT[0], y + SLOT[1]) for x, y in tape(flight, 3.2, 24)], SLOT, LIGHT, EDGE, 1.5)
panel.note("The sounds on their way, and scraps of tape in the air.")
for i in range(SOUNDS):
    panel.node(BULGE + i, outline([(-6, -5, 12, 10), (-13, -3, 7, 6), (-18, -1, 5, 2)], 1), (0, 0), WHITE, hidden=True)
for i in range(SCRAPS):
    panel.node(SCRAP + i, outline([(-7, -4, 7, 3), (-3, -4, 3, 8), (-3, 1, 10, 3)], 1), (0, 0), LIGHT, hidden=True)

# Shades: the tape and the coils behind it, dark, open and thin; then a sound on its first, second and later passes.
palette = [("#747474", 1.5, EDGE), ("#525252", 1.5, EDGE), ("#CBCBCB", 1.5, EDGE), ("#8A8A8A", 1.5, EDGE), ("#9A9A9A", 1.5, EDGE), ("#6A6A6A", 1.5, EDGE),
           (WHITE, 1, EDGE), (LIGHT, 1, EDGE), (GREY, 1, EDGE), (MID, 1, EDGE)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

pairs = lambda at, back=False: ", ".join(f"{{{round(x)}, {round(y)}}}" for x, y in (at((STEPS - i if back else i) / STEPS) for i in range(STEPS + 1)))
coils = ",\n".join("    {" + pairs(coil(r), r & 1) + "}" for r in range(ROWS))
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned haze = {HAZE}, spool = {SPOOL}, spoke = {SPOKE}, flash = {FLASH}, body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, phones = {PHONES};
const unsigned loop = {LOOP}, tape = {TAPE}, bulge = {BULGE}, scrap = {SCRAP};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, row_count = {ROWS}, bulge_count = {SOUNDS}, scrap_count = {SCRAPS};
const unsigned row_node[{ROWS}] = {{{", ".join(map(str, ROW_NODE))}}};
const unsigned mark_shade = 6, mark_shades = 4;

// Places, px.
const i32 heap_x = {HEAP_X}, ground = {GROUND}, lift = {LIFT}, slot_x = {SLOT[0]}, slot_y = {SLOT[1]}, flight_length = {FLIGHT}, haze_y = 122;
const i32 spool_x[2] = {{{SPOOLS[0][0]}, {SPOOLS[1][0]}}}, spool_y = {SPOOLS[0][1]};

// The way of a sound: along the flight from the slot, then along each coil, in {STEPS} steps.
const i32 steps = {STEPS};
const opxy::i16 flight[{STEPS + 1}][2] = {{{pairs(flight)}}};
const opxy::i16 coil[{ROWS}][{STEPS + 1}][2] = {{
{coils}
}};
}}
}}
""")
print(f"{NODES} nodes, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
