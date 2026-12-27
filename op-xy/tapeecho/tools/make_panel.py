#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the
same places and numbers for display.cpp), and refreshes this machine's copies of the
shared files. Run it after changing a number here, and commit what it writes:

    python3 tools/make_panel.py

The picture: Clawd, in headphones, stands at a reel-to-reel tape machine. Each sound
that goes in is a mark on the tape, riding from the record head to the play head.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "tools"
sys.path.insert(0, str(TOOLS))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, outline  # noqa: E402
from clawd_art import clawd, oval_boxes, still_legs  # noqa: E402
import fx_files  # noqa: E402
fx_files.refresh(ROOT)

S = 6                       # one Clawd unit, px
FEET = (78, 196)            # Clawd's feet
REELS = ((270, 102), (396, 102))
REEL_R = 33
TAPE_Y = 174                # the tape's run past the heads
REC_X, PLAY_X = 258, 408    # the record head and the play head
MARKS = 4

BODY = 0                    # the body, two open eyes, two shut
PHONES = BODY + 5
REEL = PHONES + 1           # each reel's spokes
TAPE = REEL + 2
FLASH = TAPE + 1            # the play head lights as a repeat sounds
MARK = FLASH + 1
NODES = MARK + MARKS

panel = Panel("tapeecho")
panel.note("The floor.")
floor_dots = dots(panel, 204, 220, lambda x, y: 0.3 if (x // 8 + y // 8) % 2 == 0 else 0, step=8)

panel.note("The tape machine: its case, the reels' discs and the two heads.")
for x, y, w, h in ((216, 54, 234, 3), (216, 189, 234, 3), (216, 54, 3, 138), (447, 54, 3, 138)):
    panel.still(box(x, y, w, h), DIM)
for cx, cy in REELS:
    panel.still(outline([(cx + x, cy + y, w, h) for x, y, w, h in oval_boxes(REEL_R, REEL_R)]), FAINT)
for x in (REC_X, PLAY_X):
    panel.still(outline([(x - 9, TAPE_Y - 21, 18, 9), (x - 6, TAPE_Y - 12, 12, 6)]), MID)
panel.note("The tape from each reel down to the heads.")
for (cx, cy), x in zip(REELS, (REC_X, PLAY_X)):
    for k in range(8):
        panel.still(box(cx - REEL_R + (x - cx + REEL_R) * k / 8 if x < cx else cx + REEL_R - (cx + REEL_R - x) * k / 8,
                        cy + (TAPE_Y - 24 - cy) * k / 8, 3, 6), DIM)

panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
still_legs(panel, FEET, S)
panel.note("Clawd: the body, the eyes and the headphones. All share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S, legs=False) == PHONES
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(PHONES, outline([(bx - 6, by - 6, 12 * S + 12, 3), (bx - 6, by - 3, 3, 9), (bx + 12 * S + 3, by - 3, 3, 9),
                            (bx - 9, by + 6, 9, 15), (bx + 12 * S, by + 6, 9, 15)]), FEET, LIGHT)

panel.note("The reels' spokes: display.cpp turns them while the tape sounds.")
spokes = outline([(-30, -4.5, 60, 9), (-4.5, -30, 9, 60)], 1.5)
for k, centre in enumerate(REELS):
    panel.node(REEL + k, [(x + centre[0], y + centre[1]) for x, y in spokes], centre, LIGHT)
panel.note("The tape past the heads: Tone sets its shade. Then the play head's flash and the marks.")
panel.node(TAPE, box(REC_X - 18, TAPE_Y - 6, PLAY_X - REC_X + 36, 3), (0, 0), GREY)
panel.node(FLASH, box(PLAY_X - 9, TAPE_Y - 30, 18, 6), (0, 0), WHITE, hidden=True)
for i in range(MARKS):
    panel.node(MARK + i, box(-3, -9, 6, 9), (0, 0), CLAWD, hidden=True)

# Shades: the tape from dark to thin, then a mark on its first, second and later passes.
mix = lambda k: "#" + "".join(f"{round(int(CLAWD[i:i + 2], 16) * k):02X}" for i in (1, 3, 5))
palette = [(DIM, 0.5), (MID, 0.5), (GREY, 0.5), (LIGHT, 0.5), (CLAWD, 0.5), (mix(0.68), 0.5), (mix(0.43), 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, phones = {PHONES}, reel = {REEL}, tape = {TAPE};
const unsigned flash = {FLASH}, mark = {MARK};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, mark_count = {MARKS};
const unsigned tape_shade = 0, tape_shades = 4, mark_shade = 4, mark_shades = 3;

// Places, px.
const i32 feet_x = {FEET[0]}, feet_y = {FEET[1]}, tape_y = {TAPE_Y}, rec_x = {REC_X}, play_x = {PLAY_X};
const i32 reel_x[2] = {{{REELS[0][0]}, {REELS[1][0]}}}, reel_y = {REELS[0][1]};
}}
}}
""")
print(f"{NODES} nodes, {floor_dots} floor dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
