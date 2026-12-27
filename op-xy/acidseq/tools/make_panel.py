#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork) and display_tables.h (the same
places and numbers for display.cpp), and copies the generator op-1/common/acidgen.h here, as a machine
folder must build on its own. Run it after changing a number here or that file, and commit all:

    python3 tools/make_panel.py

The picture: the pattern of the chosen key as a level. Every step is a platform, higher
for a higher note, wider for a longer note, white for an accent, and joined to the next by
a stair where it slides. Clawd hops from platform to platform as the line plays. Above
the level sits a strip of the 24 keys: orange for the chosen key, underlined for the one
playing. The header is the page's own: four names over four values that follow what the
encoders do right now (make, play, either Shift row, or the edit view).
"""
import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box  # noqa: E402
from clawd_art import clawd  # noqa: E402

STEPS, KEYS = 16, 24
COL0, COLW = 16, 28               # the level's columns
WIDTHS = (8, 14, 22)              # a short, a half and a long note's platform
THICK = 4
INSET = 3                         # a platform starts this far into its column
FLOOR = 198                       # rests and the ground
ZERO_Y, PX_PER_SEMI = 150, 3      # a step at the root's own height; px a semitone
TOP_Y = 72                        # no platform higher than this
KEY_X, KEY_W, KEY_Y = 48, 16, 44
S = 2                             # one Clawd unit, px

# Node numbers.
PLATFORM = 0                      # three a step: short, half, long
LINK = PLATFORM + 3 * STEPS       # one a step: the stair of a slide
CURSOR = LINK + STEPS
CHOSEN = CURSOR + 1
PLAYING = CHOSEN + 1
BODY = PLAYING + 1                # the body, two open eyes, two shut
NODES = BODY + 5
# Text slots: four names, four values, the line at the bottom.
TEXTS = 9

GENERATOR = ROOT.parents[1] / "op-1" / "common" / "acidgen.h"
if GENERATOR.is_file():            # not in a download of this machine alone
    shutil.copyfile(GENERATOR, ROOT / "acidgen.h")
panel = Panel("acidseq")
p = panel.prefix
panel.note("The page's own header: a black cover over the stock one, four names and four values.")
panel.still(box(0, 0, 480, 38), BLACK)
for col in range(4):
    panel.out.append(f'<text id="{p}_text_{col}" transform="matrix(1 0 0 1 {5 + 120 * col} 12)" fill="{GREY}" '
                     f'font-family="UniversNextPro-Light" font-size="10px">-</text>')
for col in range(4):
    panel.out.append(f'<text id="{p}_text_{4 + col}" transform="matrix(1 0 0 1 {5 + 120 * col} 31)" fill="{WHITE}" '
                     f'font-family="UniversNextPro-Light" font-size="17.4px">-</text>')
panel.out.append(f'<text id="{p}_text_8" transform="matrix(1 0 0 1 5 214)" fill="{MID}" '
                 f'font-family="UniversNextPro-Light" font-size="10px">-</text>')

panel.note("The 24 keys: still boxes, the two octaves a little apart.")
key_x = lambda k: KEY_X + KEY_W * k + (4 if k >= 12 else 0)
for k in range(KEYS):
    panel.still(box(key_x(k), KEY_Y, 12, 6), FAINT)

panel.note("The ground, and a tick under every step.")
panel.still(box(COL0, FLOOR, COLW * STEPS, 1), FAINT)
for i in range(STEPS):
    panel.still(box(COL0 + COLW * i + INSET, FLOOR + 3, 2 if i % 4 else 6, 2), DIM)

panel.note("Platforms: three widths a step, only one of them shown.")
for i in range(STEPS):
    for g, w in enumerate(WIDTHS):
        panel.node(PLATFORM + 3 * i + g, box(0, 0, w, THICK), (0, 0), GREY, hidden=True)
panel.note("Slides: a stair from a step to the next.")
for i in range(STEPS):
    panel.node(LINK + i, box(0, 0, COLW - WIDTHS[2], THICK), (0, 0), GREY, hidden=True)

panel.note("The edit view's cursor, the chosen key and the playing key.")
panel.node(CURSOR, box(0, 0, COLW - 2, 2), (0, 0), CLAWD, hidden=True)
panel.node(CHOSEN, box(0, 0, 12, 6), (0, 0), CLAWD, hidden=True)
panel.node(PLAYING, box(0, 0, 12, 2), (0, 0), WHITE, hidden=True)

panel.note("Clawd: the body with its legs, then the eyes. All share the pivot at the feet.")
assert clawd(panel, BODY, (0, 0), S) == NODES

palette = [(GREY, 0.5), (WHITE, 0.5), (DIM, 0.5), (CLAWD, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace acidseq {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned platform = {PLATFORM}, link = {LINK}, cursor = {CURSOR}, chosen = {CHOSEN}, playing = {PLAYING};
const unsigned body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3};
const unsigned node_count = {NODES}, text_count = {TEXTS}, palette_count = {len(palette)};
// Palette: a plain step, an accent, a step the line doesn't reach, Clawd's orange.
const unsigned shade_plain = 0, shade_accent = 1, shade_dim = 2, shade_orange = 3;

// Places, px.
const i32 column_x = {COL0}, column_width = {COLW}, inset = {INSET}, long_width = {WIDTHS[2]};
const i32 floor_y = {FLOOR}, zero_y = {ZERO_Y}, px_per_semitone = {PX_PER_SEMI}, top_y = {TOP_Y};
const i32 key_x = {KEY_X}, key_width = {KEY_W}, key_y = {KEY_Y}, key_gap = 4;
const i32 name_y = 12, value_y = 31, line_y = 214, text_x = 5, text_step = 120;
}}
}}
""")
print(f"{NODES} nodes, {TEXTS} texts, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
