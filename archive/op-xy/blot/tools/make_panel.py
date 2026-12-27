#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork), display_tables.h (the same
places and numbers for display.cpp) and tables.h (the engine's tables). Run it after
changing a number here, and commit all three:

    python3 tools/make_panel.py

The picture: Clawd, in a beret, paints an ink blot on a folded page. The blot is four
pairs of lobes mirrored about the fold, with spikes above and below, drips under it
and droplets that fly off on accented notes.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, outline, two_page_header  # noqa: E402
from clawd_art import clawd, oval_boxes, still_legs  # noqa: E402

S = 6                             # one Clawd unit, px
FEET = (102, 198)                 # Clawd's feet
FOLD, MIDDLE = 336, 122           # the page's fold, and the blot's middle
PAIRS = 4                         # pairs of lobes
LOBE_RX, LOBE_RY = 24, 12         # a lobe as drawn: the screen scales it up to twice this
ROWS = [-39, -13, 13, 39]         # the pairs' heights about the middle
SHARE = [56, 100, 76, 92]         # each pair's size, percent of the blot's
SPIKES, DROPLETS, DRIPS = 6, 8, 3

# Node numbers.
HEADER = 0
ROUND = 8                         # a left and a right round lobe a pair
SQUARE = ROUND + 2 * PAIRS        # and a left and a right square one
SPIKE = SQUARE + 2 * PAIRS
DRIP = SPIKE + SPIKES
DROPLET = DRIP + DRIPS
BODY = DROPLET + DROPLETS         # the body, two open eyes, two shut
BERET = BODY + 5
BRUSH = BERET + 1
NODES = BRUSH + 1

panel = Panel("blot")
two_page_header(panel, HEADER)

panel.note("The floor, and the page: its corners and its fold.")
floor_dots = dots(panel, 204, 220, lambda x, y: 0.3 if (x // 8 + y // 8) % 2 == 0 else 0, step=8)
for x, y, dx, dy in ((228, 46, 1, 1), (444, 46, -1, 1), (228, 198, 1, -1), (444, 198, -1, -1)):
    panel.still(outline([(min(x, x + 12 * dx), y if dy > 0 else y - 3, 12, 3), (x if dx > 0 else x - 3, min(y, y + 12 * dy), 3, 12)]), DIM)
for y in range(46, 198, 12):
    panel.still(box(FOLD - 1.5, y, 3, 6), FAINT)

panel.note("The blot: round and square lobes either side of the fold; display.cpp shows one kind a pair.")
round_lobe = outline(oval_boxes(LOBE_RX, LOBE_RY))
square_lobe = outline([(-LOBE_RX, -LOBE_RY, 2 * LOBE_RX, 2 * LOBE_RY)])
for i in range(2 * PAIRS):
    panel.node(ROUND + i, round_lobe, (0, 0), LIGHT, hidden=True)
for i in range(2 * PAIRS):
    panel.node(SQUARE + i, square_lobe, (0, 0), LIGHT, hidden=True)
panel.note("Spikes (resonance): drawn pointing up from their base; display.cpp turns the lower three over.")
spike = outline([(-6, -6, 12, 6), (-3, -15, 6, 9), (-1.5, -27, 3, 12)], 1.5)
for i in range(SPIKES):
    panel.node(SPIKE + i, spike, (0, 0), LIGHT, hidden=True)
panel.note("Drips (drive): hanging from their top.")
drip = outline([(-1.5, 0, 3, 18), (-3, 18, 6, 6)], 1.5)
for i in range(DRIPS):
    panel.node(DRIP + i, drip, (0, 0), LIGHT, hidden=True)
panel.note("Droplets (accent).")
for i in range(DROPLETS):
    panel.node(DROPLET + i, box(-3, -3, 6, 6), (0, 0), WHITE, hidden=True)

panel.note("Clawd's legs stand still behind the body: a dip hides more of them, a rise shows more.")
still_legs(panel, FEET, S)
panel.note("Clawd: the body, the eyes, the beret, the brush. All share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S, legs=False) == BERET
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(BERET, outline([(bx + 3, by - 6, 12 * S - 6, 6), (bx + 12, by - 9, 12 * S - 24, 3), (bx + 6 * S, by - 12, 3, 3)]), FEET, MID)
hand = (bx + 14 * S - 3, by + 5 * S)                           # the brush runs up and away from the right hand
tip = (hand[0] + 39, hand[1] - 39)                             # one outline: the handle and the tip
panel.node(BRUSH, outline([(hand[0] + 3 * i, hand[1] - 3 * i, 6, 3) for i in range(13)]
                          + [(tip[0] - 3, tip[1] - 3, 12, 6), (tip[0], tip[1] - 9, 12, 6), (tip[0] + 6, tip[1] - 12, 6, 3)]), FEET, LIGHT)

# Shades: the ink, lighter while a note's envelope is open; an accent's flash.
palette = [(BLACK, 0.5), (GREY, 0.5), (LIGHT, 0.5), (WHITE, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

cut = lambda values: ", ".join(str(v) for v in values)
angles = [(round(1024 * math.cos(a)), round(1024 * math.sin(a))) for a in (math.radians(22.5 + 45 * k) for k in range(DROPLETS))]
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace blot {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned header = {HEADER}, round_lobe = {ROUND}, square_lobe = {SQUARE}, spike = {SPIKE}, drip = {DRIP}, droplet = {DROPLET};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, beret = {BERET}, brush = {BRUSH};
const unsigned node_count = {NODES}, palette_count = {len(palette)};
const unsigned pair_count = {PAIRS}, spike_count = {SPIKES}, drip_count = {DRIPS}, droplet_count = {DROPLETS};

// Places, px.
const i32 feet_x = {FEET[0]}, feet_y = {FEET[1]}, fold_x = {FOLD}, middle_y = {MIDDLE};
const i32 lobe_rx = {LOBE_RX}, lobe_ry = {LOBE_RY};
const i32 pair_row[{PAIRS}] = {{{cut(ROWS)}}};       // each pair's height about the middle, at the blot's drawn size
const i32 pair_share[{PAIRS}] = {{{cut(SHARE)}}};    // each pair's size, percent
// The droplets' ways out: cosine and sine, Q10.
const i32 droplet_cos[{DROPLETS}] = {{{cut(c for c, s in angles)}}};
const i32 droplet_sin[{DROPLETS}] = {{{cut(s for c, s in angles)}}};
}}
}}
""")

# --- tables.h: blot's tables, worked out again for the OP-XY's 44.1 kHz ---------------
POINTS = 73
stage, feedback = [], []
for i in range(POINTS):
    fx = 30 * 2 ** (i / 8) / 44100 / math.sqrt(2)   # Open303's TeeBeeFilter, TB_303 mode
    stage.append(round(65536 * (0.00045522346 + 6.1922189 * fx) / (1.0 + 12.358354 * fx + 4.4156345 * fx * fx)))
    feedback.append(round(256 * (fx * (fx * (fx * (fx * (fx * (fx + 7198.6997) - 5837.7917) - 476.47308) + 614.95611) + 213.87126) + 16.998792)))
resonance = [0, 5896, 10783, 14836, 18195, 20980, 23289, 25203, 26789, 28105, 29196, 30100, 30849, 31471, 31986, 32413, 32767]
decay_ms = [40, 48, 57, 67, 80, 95, 113, 135, 160, 190, 226, 269, 320, 381, 453, 538, 640]
rows = lambda values: "\n".join("    " + ", ".join(f"{v:5d}" for v in values[i:i + 9]) + "," for i in range(0, len(values), 9))
(ROOT / "tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py: edit that and run it again. The first two tables
// are Open303's formulas (as op1r's blot_tables.h) at 44.1 kHz; the last two are blot's own.
#include <opxy/core/Types.hpp>

namespace blot {{
const int cutoff_points = {POINTS};
// The ladder's stage coefficient b0, Q16, at 30 Hz * 2^(i / 8).
const opxy::u16 stage_table[cutoff_points] = {{
{rows(stage)}
}};
// The feedback polynomial k (feedback at resonance 1; the gain is k / 17), Q8.
const opxy::u16 feedback_table[cutoff_points] = {{
{rows(feedback)}
}};
// Across a knob, 17 points: the resonance r, Q15, and the decay's time constant in ms.
const opxy::i16 resonance_table[17] = {{{cut(resonance)}}};
const opxy::i16 decay_ms_table[17] = {{{cut(decay_ms)}}};
}}
""")
print(f"{NODES} nodes, {floor_dots} floor dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
