#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: Clawd claps on the left, and a row of small, dimmer Clawds (the
echoes) answers to the right, one a repeat.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "tools"
sys.path.insert(0, str(TOOLS))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, outline  # noqa: E402
from clawd_art import body_boxes, clawd, still_legs  # noqa: E402

import fx_files  # noqa: E402
fx_files.refresh(ROOT)

S = 6                       # one Clawd unit, px
FEET = (72, 196)            # Clawd's feet
ECHOES = 6
ECHO_S = 3                  # an echo is half Clawd's size
ROW_X, ROW_Y = 172, 150     # the first echo's feet, with the two sides alike
SIDE = 30                   # how far the sides part at full spread, px

BODY = 0                    # the body, two open eyes, two shut
CLAP = BODY + 5             # a spark above each hand
ECHO = CLAP + 2
NODES = ECHO + ECHOES

panel = Panel("syncdelay")
panel.note("The floor.")
floor_dots = dots(panel, 204, 220, lambda x, y: 0.3 if (x // 8 + y // 8) % 2 == 0 else 0, step=8)
panel.note("The two sides: a mark where the left repeats stand, and one for the right.")
for y in (ROW_Y - SIDE - 42, ROW_Y + SIDE + 6):
    for x in range(150, 474, 12):
        panel.still(box(x, y, 6, 3), FAINT)

panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
still_legs(panel, FEET, S)
panel.note("Clawd: the body and the eyes. All share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S, legs=False) == CLAP
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
spark = [(-1.5, -7.5, 3, 15), (-7.5, -1.5, 15, 3)]
for k, x in enumerate((bx - 2 * S - 9, bx + 14 * S + 9)):
    panel.node(CLAP + k, outline([(x + a, by + 2 * S + b, w, h) for a, b, w, h in spark], 1.5), FEET, WHITE, hidden=True)
panel.note("The echoes: small Clawds, each about its own feet. display.cpp places and shades them.")
echo = outline(body_boxes((0, 0), ECHO_S), ECHO_S / 2)
for i in range(ECHOES):
    panel.node(ECHO + i, echo, (0, 0), CLAWD, hidden=True)

# Shades: each repeat is dimmer than the one before.
mix = lambda k: "#" + "".join(f"{round(int(CLAWD[i:i + 2], 16) * k):02X}" for i in (1, 3, 5))
palette = [(mix(k), 0.5) for k in (0.85, 0.68, 0.54, 0.43, 0.34, 0.27)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace syncdelay {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, clap = {CLAP}, echo = {ECHO};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, echo_count = {ECHOES};

// Places, px.
const i32 feet_x = {FEET[0]}, feet_y = {FEET[1]}, row_x = {ROW_X}, row_y = {ROW_Y}, side = {SIDE};
}}
}}
""")
print(f"{NODES} nodes, {floor_dots} floor dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
