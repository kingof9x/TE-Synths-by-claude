#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork), display_tables.h (the same
places and numbers for display.cpp) and tables.h (the engine's tables). Run it after
changing a number here, and commit all three:

    python3 tools/make_panel.py

The picture: the sample's own waveform across the top, a marker at each end of the
loop, and Clawd on the floor below, holding the two markers apart with a rope.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, fmt, outline, two_page_header  # noqa: E402
from clawd_art import clawd, sine_table_h  # noqa: E402

# --- The picture -----------------------------------------------------------------
WAVE_X, WAVE_W, WAVE_MID, WAVE_HALF = 24, 432, 82, 36
BINS = 96                         # the OP-XY gives a screen its sample as 96 low and high values
PATHS = 4                         # outlines the waveform is drawn with
EDGE = BINS // PATHS + 1          # points along each edge of one: its own bins and the next one's first
BIN_W = WAVE_W / BINS
FLOOR = 196
S = 5
MARK_TOP, MARK_BOTTOM = 48, 174
MARK_Y = (MARK_TOP + MARK_BOTTOM) // 2
ROPE_Y = FLOOR - 5 * S            # the middle of Clawd's arms
DASHES = 6                        # dashes of rope a side

# Node numbers: the waveform's outlines are the frame's paths, so they come first.
WAVE, HEADER = 0, PATHS
MARK = HEADER + 8                 # the start marker, then the end marker
ROPE = MARK + 2
BODY = ROPE + 2 * DASHES          # the body, two open eyes, two shut
NODES = BODY + 5

panel = Panel("stretch")
two_page_header(panel, HEADER)

panel.note("Scenery: the floor, still halftone dots under it, and the waveform's zero line.")
floor_dots = dots(panel, FLOOR + 6, 218, lambda x, y: 0.4 if (x // 8 + y // 8) % 2 == 0 else 0, step=8)
panel.still(box(WAVE_X, FLOOR, WAVE_W, 2), DIM)
for x in range(WAVE_X, WAVE_X + WAVE_W, 12):
    panel.still(box(x, WAVE_MID - 0.5, 6, 1), FAINT)

panel.note("The waveform: four outlines side by side, reshaped by display.cpp to the sample's lows and highs.")
xs = [-WAVE_W / PATHS / 2 + BIN_W / 2 + BIN_W * j for j in range(EDGE)]
for k in range(PATHS):
    origin = (WAVE_X + WAVE_W / PATHS * (k + 0.5), WAVE_MID)
    flat = [(x, -0.5) for x in xs] + [(x, 0.5) for x in reversed(xs)]
    panel.node(WAVE + k, [(x + origin[0], y + origin[1]) for x, y in flat], origin, LIGHT, LIGHT, 0.5)

panel.note("The loop's markers: the start's flag points right, the end's left.")
for k, side in enumerate((1, -1)):
    flag = (0, MARK_TOP, 9, 6) if side > 0 else (-9, MARK_TOP, 9, 6)
    grip = (0, MARK_BOTTOM - 9, 6, 9) if side > 0 else (-6, MARK_BOTTOM - 9, 6, 9)
    stem = (-3, MARK_TOP, 3, MARK_BOTTOM - MARK_TOP) if side > 0 else (0, MARK_TOP, 3, MARK_BOTTOM - MARK_TOP)
    panel.node(MARK + k, outline([stem, flag, grip]), (0, MARK_Y), WHITE, hidden=True)

panel.note("The rope from each of Clawd's hands to its marker: dashes that display.cpp spreads along it.")
for k in range(2 * DASHES):
    panel.node(ROPE + k, box(-3, -1.5, 6, 3), (0, 0), CLAWD, hidden=True)

panel.note("Clawd: the body and the eyes share the pivot at the feet.")
assert clawd(panel, BODY, (0, 0), S) == NODES

panel.note("What to do when there is no sample.")
panel.out.append('<text id="stretch_text_16" transform="matrix(1 0 0 1 24 140)" fill="#9A9A9A" font-family="UniversNextPro-Light" font-size="13px">-</text>')
panel.palette([(WHITE, 0.5)])
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace stretch {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them. The waveform's outlines are also the frame's paths.
const unsigned wave = {WAVE}, header = {HEADER}, mark = {MARK}, rope = {ROPE}, body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3};
const unsigned node_count = {NODES}, path_count = {PATHS}, edge = {EDGE}, dashes = {DASHES}, message = 16;

// The waveform: its left edge, width, zero line and half height, px; a bin's width and an outline's, Q10 px.
const i32 wave_x = {WAVE_X}, wave_width = {WAVE_W}, wave_mid = {WAVE_MID}, wave_half = {WAVE_HALF};
const i32 bin_width = {round(BIN_W * 1024)}, path_width = {round(WAVE_W / PATHS * 1024)};
// The markers, the floor and Clawd: half the body's width with its arms, and the rope's height.
const i32 mark_y = {MARK_Y}, floor_y = {FLOOR}, reach = {7 * S}, rope_y = {ROPE_Y};
}}
}}
""")

reciprocals = [round(2 ** 24 / (bpm * 10)) for bpm in range(40, 241)]
rows = "\n".join("    " + ", ".join(str(v) for v in reciprocals[i:i + 16]) + "," for i in range(0, len(reciprocals), 16))
(ROOT / "tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace stretch {{
// 2^24 / (bpm * 10) for 40..240 bpm: the project's tempo over the sample's without a division.
const opxy::u16 tempo_reciprocal[{len(reciprocals)}] = {{
{rows}
}};

{sine_table_h("stretch")}}}
""")
print(f"{NODES} nodes, {floor_dots} dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
