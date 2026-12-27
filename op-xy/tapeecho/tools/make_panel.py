#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: Clawd keeps a loop of tape going. It leaves the machine at the bottom, runs along
the floor and up over Clawd, who feeds it back in at the top in loops. display.cpp reshapes the
loops, the slack line they hang on and the arc over Clawd: they are the frame's paths.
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
FEET = (304, 212)
SPOOLS = ((44, 100), (102, 100))
SPOOL_R = 21
SLOT_X, OUT_Y, IN_Y = 136, 146, 76      # the two heads: the tape comes out below and goes back in above
FLOOR_Y = 206                           # the tape on the floor
FLOOR_END = 326                         # where the arc over Clawd takes over from it
HAND = (264, 186)
LINE = ((HAND[0] + SLOT_X + 4) // 2, 128)   # the middles the line and the arc are drawn about
ARC = (306, 166)
LOOPS, POINTS = 4, 32                   # loops of tape at the most; points of each reshaped outline
SOUNDS = 4                              # sounds on their way round the tape
EDGE = "#0E0E0E"
FLOOR_STEPS = 16                        # the floor's steps in the tables

LOOP = 0                    # the frame's paths come first: the loops, the line and the arc
STRAND = LOOP + LOOPS
OVER = STRAND + 1
HAZE = OVER + 1
RING = HAZE + 1             # a ring that goes out through the room with each sound
SPOOL = RING + 1            # the tape on each spool
SPOKE = SPOOL + 2
FLASH = SPOKE + 2           # the meter and the two heads' lights
FLOOR = FLASH + 3
BODY = FLOOR + 1            # the body, two open eyes, two shut, the headphones
PHONES = BODY + 5
MARK = PHONES + 1           # a sound on the tape, then the smaller one that trails it
NODES = MARK + 2 * SOUNDS

panel = Panel("tapeecho")
panel.note("The room: hills, a haze behind Clawd which thumps with each sound, a ring that goes out through it, and the machine's case, all under a grid that makes dots of them.")
panel.still([(0, 220), (0, 150)] + [(x, round(128 + 16 * math.sin(x / 62) + 9 * math.sin(x / 27 + 1), 1)) for x in range(140, 481, 10)] + [(480, 220)], "#2A2A2A")
panel.still(outline([(FEET[0] + x, 150 + y, w, h) for x, y, w, h in oval_boxes(132, 66, 6)], 6), "#3C3C3C")
haze = outline([(x, y, w, h) for x, y, w, h in oval_boxes(84, 48, 6)], 6)
panel.node(HAZE, [(FEET[0] + x, 164 + y) for x, y in haze], (FEET[0], 164), "#626262")
ring = [(round(100 * math.cos(i * math.pi / 20), 2), round(75 * math.sin(i * math.pi / 20), 2)) for i in range(40)]
panel.node(RING, ring, (0, 0), "none", GREY, 5, hidden=True)
for y, h, shade in ((56, 16, "#8A8A8A"), (72, 24, "#6A6A6A"), (96, 32, "#545454"), (128, 32, "#404040")):
    panel.still(box(8, y, 128, h), shade)
for k in range(44):                                         # stars
    x, y = 148 + (k * 89) % 328, 48 + (k * 53) % 72
    panel.still(box(x // 8 * 8 + 3, y // 8 * 8 + 3, 5, 5), ("#6A6A6A", "#3A3A3A", "#A0A0A0")[k % 3])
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
panel.note("The meter and the two heads, and their lights: the lower as a sound goes on, the upper as its repeat comes off.")
panel.still(box(26, 136, 94, 14), BLACK)
for i in range(9):
    panel.still(box(30 + i * 10, 139, 7, 8), FAINT)
panel.node(FLASH, outline([(30 + i * 10, 139, 7, 8) for i in range(7)] + [(30, 142.5, 67, 0.5)], 0.5), (0, 0), LIGHT, hidden=True)
for k, y in enumerate((OUT_Y, IN_Y)):
    panel.still(box(SLOT_X - 4, y - 10, 10, 20), GREY)
    panel.node(FLASH + 1 + k, box(SLOT_X - 4, y - 10, 10, 20), (0, 0), WHITE, hidden=True)


def bend(a, b, c, d, q):
    """A curve from a to d, pulled towards b and c."""
    return tuple((1 - q) ** 3 * a[k] + 3 * (1 - q) ** 2 * q * b[k] + 3 * (1 - q) * q * q * c[k] + q ** 3 * d[k] for k in (0, 1))


def floor(e):
    """The tape along the floor, from the lower head: a drop, then a long run with a slight ripple."""
    if e < 0.25:
        return bend((SLOT_X + 5, OUT_Y), (SLOT_X + 22, OUT_Y), (SLOT_X + 12, FLOOR_Y), (SLOT_X + 38, FLOOR_Y), e * 4)
    f = (e - 0.25) / 0.75
    return SLOT_X + 38 + (FLOOR_END - SLOT_X - 38) * f, FLOOR_Y - 1.5 * (1 - math.cos(f * 6 * math.pi)) * (1 - f)


def strip(points):
    return [(round(x, 2), round(y, 2)) for x, y in ribbon(points, 0.6)]


panel.note("The tape along the floor, behind Clawd.")
panel.node(FLOOR, strip([floor(i / 31) for i in range(32)]), (SLOT_X, FLOOR_Y), "none", LIGHT, 4.5)
panel.note("Clawd: the body, the eyes and the headphones. All share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S) == PHONES
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(PHONES, outline([(bx - 5, by - 5, 12 * S + 10, 3), (bx - 5, by - 2, 3, 7), (bx + 12 * S + 2, by - 2, 3, 7),
                            (bx - 8, by + 5, 8, 13), (bx + 12 * S, by + 5, 8, 13)], 1), FEET, LIGHT)
panel.note("Over Clawd and back to the machine, all reshaped by display.cpp: the arc, the slack line and the loops on it.")
half = POINTS // 2
panel.node(OVER, strip([bend((FLOOR_END, FLOOR_Y), (420, 170), (246, 90), HAND, i / (half - 1)) for i in range(half)]), ARC, "none", LIGHT, 4.5)
panel.node(STRAND, strip([(HAND[0] + (SLOT_X + 5 - HAND[0]) * i / (half - 1), HAND[1] + (IN_Y - HAND[1]) * i / (half - 1)) for i in range(half)]), LINE, "none", LIGHT, 4.5)
circle = [(math.sin(i * 2 * math.pi / POINTS), 1 - math.cos(i * 2 * math.pi / POINTS)) for i in range(POINTS)]
for k in range(LOOPS):
    panel.node(LOOP + k, [(round(-14 * x, 2), round(-14 * y, 2)) for x, y in circle], (0, 0), "none", LIGHT, 4.5, hidden=True)
panel.note("The sounds on their way round.")
for i in range(SOUNDS):
    panel.node(MARK + 2 * i, box(-5.5, -5.5, 11, 11), (0, 0), WHITE, hidden=True)
    panel.node(MARK + 2 * i + 1, box(-3.5, -3.5, 7, 7), (0, 0), WHITE, hidden=True)

# Shades: the tape as a line, then as a wound spool, dark, open and thin; then a sound on its first, second and later rounds.
palette = [("#747474", 4.5), ("#CBCBCB", 4.5), ("#9A9A9A", 3), ("#747474", 1.5, EDGE), ("#CBCBCB", 1.5, EDGE), ("#9A9A9A", 1.5, EDGE),
           (WHITE, 1.5, EDGE), (LIGHT, 1.5, EDGE), (GREY, 1.5, EDGE), (MID, 1.5, EDGE)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())


def pairs(points, scale=1):
    return ", ".join("{%d, %d}" % (round(x * scale), round(y * scale)) for x, y in points)


(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them. The loops, the line and the arc are also the frame's paths.
const unsigned loop = {LOOP}, line = {STRAND}, arc = {OVER}, haze = {HAZE}, ring = {RING}, spool = {SPOOL}, spoke = {SPOKE}, flash = {FLASH}, floor = {FLOOR};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, phones = {PHONES}, mark = {MARK};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, loop_count = {LOOPS}, mark_count = {SOUNDS}, points = {POINTS};
const unsigned wound_shade = 3, mark_shade = 6, mark_shades = 4;

// Places, px. The line and the arc are drawn about their own middles.
const i32 feet_x = {FEET[0]}, feet_y = {FEET[1]}, slot_x = {SLOT_X}, in_y = {IN_Y}, floor_y = {FLOOR_Y}, floor_end = {FLOOR_END}, hand_x = {HAND[0]}, hand_y = {HAND[1]};
const i32 line_x = {LINE[0]}, line_y = {LINE[1]}, arc_x = {ARC[0]}, arc_y = {ARC[1]}, haze_y = 164, top = 45;
const i32 spool_x[2] = {{{SPOOLS[0][0]}, {SPOOLS[1][0]}}}, spool_y = {SPOOLS[0][1]};

// The tape along the floor, from the lower head, in {FLOOR_STEPS} steps, px; and once round a loop: sine and 1 - cosine, Q10.
const i32 floor_steps = {FLOOR_STEPS};
const opxy::i16 floor_at[{FLOOR_STEPS + 1}][2] = {{{pairs([floor(i / FLOOR_STEPS) for i in range(FLOOR_STEPS + 1)])}}};
const opxy::i16 round_at[{POINTS}][2] = {{{pairs(circle, 1024)}}};
}}
}}
""")
print(f"{NODES} nodes, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
