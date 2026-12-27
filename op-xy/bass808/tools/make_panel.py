#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork), display_tables.h (the same
places and numbers for display.cpp) and tables.h (the engine's tables). Run it after
changing a number here, and commit all three:

    python3 tools/make_panel.py

The picture: Clawd, in headphones, stands on a speaker lying on the floor. Each note
makes Clawd jump and sends waves out across the floor: a ring that grows from the
speaker, then a pair of arcs that carry on to the edges of the screen.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, outline, two_page_header  # noqa: E402
from clawd_art import clawd, oval_boxes, sine_table_h  # noqa: E402

CX, FLOOR = 240, 184              # the speaker's middle
S = 6                             # one Clawd unit, px
FEET = (CX, FLOOR - 12)           # Clawd stands on the speaker's far edge
RING_RX, RING_RY = 60, 15         # a ring as drawn: the screen scales it up to twice this
WAVES = 6                         # waves on the floor at once
ARC_R = 170                       # the radius the arcs are drawn for

# Node numbers.
HEADER = 0
RING, ARC = 8, 8 + WAVES          # a ring a wave, then a left and a right arc a wave
CONE = ARC + 2 * WAVES
PHONES = CONE + 1
BODY = PHONES + 1                 # the body, two open eyes, two shut
SPARK = BODY + 5
NODES = SPARK + 2

panel = Panel("bass808")
two_page_header(panel, HEADER)

panel.note("The floor: still halftone dots, thinner toward the speaker.")
floor_dots = dots(panel, 150, 218, lambda x, y: 0.2 + 0.5 * min(1.0, abs(x - CX) / 240) if (x // 8 + y // 8) % 2 == 0 and abs(x - CX) > 70 + (y - 150) else 0, step=8)

panel.note("Waves: a ring that grows from the speaker, then two arcs that carry on outward.")
ring = outline(oval_boxes(RING_RX, RING_RY))
for i in range(WAVES):
    panel.node(RING + i, ring, (0, 0), "none", LIGHT, 1.5, hidden=True)
ry = ARC_R * RING_RY / RING_RX
arc = []
edge = lambda y: -ARC_R * math.sqrt(max(0.0, 1 - (y / ry) ** 2))
for j in range(-8, 8):
    x0, x1 = (round(edge(y * 3) / 3) * 3 for y in (j, j + 1))
    arc.append((min(x0, x1), j * 3, abs(x1 - x0) + 3, 3))
left = outline(arc)
right = [(-x, y) for x, y in left][::-1]
for i in range(WAVES):
    panel.node(ARC + 2 * i, left, (-ARC_R, 0), LIGHT, hidden=True)
    panel.node(ARC + 2 * i + 1, right, (ARC_R, 0), LIGHT, hidden=True)

panel.note("The speaker, lying on the floor: its rim, the cone (which swells on a note) and the cap.")
panel.still(outline([(x + CX, y + FLOOR, w, h) for x, y, w, h in oval_boxes(66, 18)]), GREY)
panel.still(outline([(x + CX, y + FLOOR, w, h) for x, y, w, h in oval_boxes(57, 15)]), BLACK)
panel.node(CONE, outline([(x + CX, y + FLOOR, w, h) for x, y, w, h in oval_boxes(36, 9)]), (CX, FLOOR), DIM)
panel.still(outline([(x + CX, y + FLOOR, w, h) for x, y, w, h in oval_boxes(12, 3)]), LIGHT)

panel.note("Clawd: headphones behind the body, then the body with its legs, then the eyes. All share the pivot at the feet.")
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(PHONES, outline([(bx - 6, by - 6, 12 * S + 12, 3), (bx - 6, by - 3, 3, 9), (bx + 12 * S + 3, by - 3, 3, 9),
                            (bx - 9, by + 6, 9, 3 * S), (bx + 12 * S, by + 6, 9, 3 * S)]), FEET, LIGHT)
assert clawd(panel, BODY, FEET, S) == SPARK

panel.note("The click: a spark either side of the speaker.")
plus = outline([(-3, -9, 6, 18), (-9, -3, 18, 6)])
for k in range(2):
    panel.node(SPARK + k, plus, (0, 0), WHITE, hidden=True)

# Shades: the waves go from dim to white with drive, with a heavier line.
palette = [(BLACK, 0.5), (DIM, 1), (MID, 1.5), (GREY, 1.5), (LIGHT, 2), (WHITE, 2.5), (FAINT, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace bass808 {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned header = {HEADER}, ring = {RING}, arc = {ARC}, cone = {CONE}, phones = {PHONES};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, spark = {SPARK};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, wave_count = {WAVES};

// Places, px.
const i32 centre_x = {CX}, floor_y = {FLOOR}, feet_y = {FEET[1]};
const i32 ring_radius = {RING_RX}, arc_radius = {ARC_R};
}}
}}
""")

# --- tables.h: the engine's ---------------------------------------------------
# Envelope steps every 8 samples at 44.1 kHz (the OP-1 build's every 16 at 88.2 kHz).
decay_s = [0.15 * (20 / 0.15) ** (i / 16) for i in range(17)]            # to silence (-60 dB)
decay = [round((1 - math.exp(-8 / 44100 / (t / 6.9))) * (1 << 20)) for t in decay_s]
punch_ms = [6 * 20 ** (i / 16) for i in range(17)]
punch = [round((1 - math.exp(-8 / 44.1 / t)) * 65536) for t in punch_ms]
room = [round(32768 / (1 + i / 8)) for i in range(14)]
cut = lambda values: ", ".join(str(v) for v in values)
(ROOT / "tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace bass808 {{
// Across a knob, 17 points. Decay: the share of the level lost every 8 samples, Q20
// ({decay_s[0]:.2f} to {decay_s[-1]:.0f} s to silence). Punch time: the same for the pitch drop, Q16
// ({punch_ms[0]:.0f} to {punch_ms[-1]:.0f} ms).
const opxy::u16 decay_steps[17] = {{{cut(decay)}}};
const opxy::u16 punch_steps[17] = {{{cut(punch)}}};
// 1 / (1 + i / 8), Q15: room for the sub and the click.
const opxy::u16 room_table[14] = {{{cut(room)}}};
{sine_table_h("bass808")}}}
""")
print(f"{NODES} nodes, {floor_dots} floor dots, ring {len(ring)} points, arc {len(left)} points, "
      f"{(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
