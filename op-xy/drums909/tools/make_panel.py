#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork), display_tables.h (the same
places and numbers for display.cpp) and tables.h (the kit's sounds). Run it after
changing a number in it, and commit all three:

    python3 tools/make_panel.py

The picture: Clawd, in shades and headphones, behind a table with a 909 on it, a
speaker stack either side, lamps and a strobe overhead and a crowd in front.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, fmt, outline  # noqa: E402
from clawd_art import body_boxes, oval_boxes, sine_table_h  # noqa: E402
from drumkit_tables import TONE, METAL, BELL, CLAP, OPENS, sounds_h  # noqa: E402

# --- The kit's sounds: one a key, from the lowest key (F) up ---------------------
PIECES = ["kick", "snare", "hat", "tom", "ride", "crash"]
HAT = 1
SOUNDS = [
    # kind, choke, piece, f1, f2, decay, pitch depth, pitch ms, noise, noise ms, level, name
    (TONE, 0, "kick", 52, 0, 150, 900, 9, 14000, 3, 32767, "kick"),
    (TONE, 0, "kick", 48, 0, 420, 800, 10, 12000, 3, 32767, "kick lng"),
    (TONE, 0, "snare", 185, 330, 50, 200, 8, 30000, 110, 26000, "snare"),
    (TONE, 0, "snare", 500, 1050, 7, 100, 3, 10000, 5, 26000, "rim shot"),
    (TONE, 0, "snare", 220, 390, 40, 200, 7, 32000, 80, 26000, "snare br"),
    (CLAP, 0, "snare", 0, 0, 130, 0, 0, 0, 0, 30000, "clap"),
    (TONE, 0, "tom", 85, 0, 200, 400, 30, 5000, 20, 30000, "tom low"),
    (METAL, HAT, "hat", 6000, 0, 26, 0, 0, 26000, 0, 20000, "hat cl"),
    (TONE, 0, "tom", 125, 0, 170, 400, 26, 5000, 20, 30000, "tom mid"),
    (METAL, HAT | OPENS, "hat", 6000, 0, 300, 0, 0, 26000, 0, 20000, "hat open"),
    (TONE, 0, "tom", 180, 0, 140, 400, 22, 5000, 20, 30000, "tom high"),
    (METAL, 0, "crash", 3500, 0, 1100, 0, 0, 30000, 0, 18000, "crash"),
    (TONE, 0, "kick", 50, 0, 200, 400, 14, 3000, 3, 32767, "kick sft"),
    (METAL, 0, "ride", 5000, 0, 700, 0, 0, 12000, 0, 16000, "ride"),
    (TONE, 0, "snare", 160, 290, 60, 200, 9, 28000, 130, 26000, "snare lo"),
    (TONE, 0, "snare", 700, 1500, 4, 0, 0, 6000, 3, 24000, "rim sht"),
    (TONE, 0, "snare", 200, 350, 30, 150, 6, 24000, 45, 22000, "snare gh"),
    (CLAP, 0, "snare", 0, 0, 45, 0, 0, 0, 0, 30000, "clap sht"),
    (TONE, 0, "kick", 58, 0, 100, 1200, 6, 20000, 4, 32767, "kick hrd"),
    (METAL, HAT, "hat", 6000, 0, 50, 0, 0, 26000, 0, 18000, "hat ped"),
    (TONE, 0, "tom", 68, 0, 260, 400, 34, 5000, 20, 30000, "tom flr"),
    (METAL, HAT | OPENS, "hat", 6000, 0, 600, 0, 0, 26000, 0, 20000, "hat long"),
    (BELL, 0, "ride", 587, 845, 260, 0, 0, 0, 0, 22000, "ride bel"),
    (METAL, 0, "crash", 4500, 0, 450, 0, 0, 30000, 0, 18000, "crash sh"),
]

# --- The picture -----------------------------------------------------------------
CX, FLOOR = 240, 192
S = 6
FEET = (CX, 153)                  # behind the table, which hides what is below its top
TABLE = (168, 141, 144, 36)       # x, y, width, height
PADS = (210, 165, 60, 6)
SPEAKERS = (84, 396)              # the stacks' middles
CONE_Y = 156
LAMPS = (150, 330)                # the crash's lamp, then the ride's
LAMP_Y = 51                       # where a lamp hangs from
STROBE = (204, 24, 72, 6)
EMITTER = (CX, 36)                # where the beams come from
BEAM = 64                         # a beam as drawn, px: the screen doubles it
BEAM_ANGLES = (22, 36, 50, 64)    # degrees either side of straight down
CROWD = (120, 180)                # the crowd's left end and the top of its heads
KEYS_X, KEYS_Y, KEY_W, KEY_STEP = 61, 202, 12, 15

# Node numbers.
CONE, STROBE_NODE, PADS_NODE, RIDE_NODE, CRASH_NODE = 0, 2, 3, 4, 5
LASER = 6
PHONES, BODY, SHADES, CROWD_NODE = 8, 9, 10, 11
SPARK = 12
SPARKS = 4
MARK = SPARK + SPARKS             # over the key last played, then under the key selected
NODES = MARK + 2

panel = Panel("drums909")
panel.note("Scenery: still halftone dots either side, the floor, what the lights hang from.")
side_dots = dots(panel, 28, 188, lambda x, y: 0.3 + 0.4 * (abs(x - CX) > 220) if abs(x - CX) > 190 and (x // 8 + y // 8) % 2 == 0 else 0, step=8)
panel.still(box(40, FLOOR, 400, 2), DIM)
for x in LAMPS:
    panel.still(box(x - 1.5, 21, 3, LAMP_Y - 21), DIM)

panel.note("The beams, behind everything: drawn pointing down from the emitter; display.cpp turns and doubles them.")
for k in range(2):
    panel.node(LASER + k, box(-1.5, 0, 3, BEAM), (0, 0), WHITE, hidden=True)

panel.note("Clawd: headphones behind the body, then the body, then the shades. All share the pivot at the feet.")
bx, by = FEET[0] - 6 * S, FEET[1] - 10 * S
panel.node(PHONES, outline([(bx - 6, by - 6, 12 * S + 12, 3), (bx - 6, by - 3, 3, 9), (bx + 12 * S + 3, by - 3, 3, 9),
                            (bx - 9, by + 6, 9, 3 * S), (bx + 12 * S, by + 6, 9, 3 * S)]), FEET, LIGHT)
panel.node(BODY, outline(body_boxes(FEET, S, legs=False), S / 2), FEET, CLAWD)
panel.node(SHADES, outline([(bx + 9, by + 12, 21, 9), (bx + 30, by + 12, 12, 3), (bx + 42, by + 12, 21, 9)]), FEET, BLACK)

panel.note("The table, with a platter either side and the 909 on its front.")
tx, ty, tw, th = TABLE
panel.still(box(tx, ty, tw, th), DIM)
panel.still(box(tx + 3, ty + 3, tw - 6, th - 6), BLACK)
for x in (tx + 6, tx + tw - 42):
    panel.still(box(x, ty - 3, 36, 3), LIGHT)
for x in (tx + 6, tx + tw - 9):
    panel.still(box(x, ty + th, 3, FLOOR - ty - th), DIM)
DIGITS = {"8": ["111", "101", "111", "101", "111"], "0": ["111", "101", "101", "101", "111"], "9": ["111", "101", "111", "001", "111"]}
for k, digit in enumerate("909"):
    x0, y0 = CX - 16.5 + k * 12, ty + 6
    panel.still(box(x0, y0, 9, 15), GREY)
    for r, row in enumerate(DIGITS[digit]):
        for c, on in enumerate(row):
            if on == "0":
                panel.still(box(x0 + 3 * c, y0 + 3 * r, 3, 3), BLACK)
panel.note("Its pads light on the toms.")
px, py, pw, ph = PADS
panel.node(PADS_NODE, box(px, py, pw, ph), (px + pw // 2, py), MID)
for i in range(12, pw, 15):
    panel.still(box(px + i, py, 3, ph), BLACK)

panel.note("A speaker stack either side: the cones light and jump on the kicks.")
for k, x in enumerate(SPEAKERS):
    panel.still(box(x - 27, 105, 54, FLOOR - 105), DIM)
    panel.still(box(x - 24, 108, 48, FLOOR - 111), BLACK)
    panel.still(outline([(a + x, b + 120, w, h) for a, b, w, h in oval_boxes(9, 6)]), GREY)
    panel.node(CONE + k, outline([(a + x, b + CONE_Y, w, h) for a, b, w, h in oval_boxes(21, 21)]), (x, CONE_Y), MID)
    panel.still(outline([(a + x, b + CONE_Y, w, h) for a, b, w, h in oval_boxes(15, 15)]), BLACK)
    panel.still(outline([(a + x, b + CONE_Y, w, h) for a, b, w, h in oval_boxes(6, 6)]), DIM)

panel.note("Overhead: a lamp for the crash, one for the ride, and the strobe that flashes on the snares.")
for node, x in ((CRASH_NODE, LAMPS[0]), (RIDE_NODE, LAMPS[1])):
    panel.node(node, outline([(x - 6, LAMP_Y, 12, 3), (x - 9, LAMP_Y + 3, 18, 6), (x - 12, LAMP_Y + 9, 24, 6)]), (x, LAMP_Y), MID)
sx, sy, sw, sh = STROBE
panel.node(STROBE_NODE, box(sx, sy, sw, sh), (sx + sw // 2, sy), MID)
panel.still(box(EMITTER[0] - 6, sy + sh, 12, EMITTER[1] - sy - sh + 3), GREY)

panel.note("The crowd, in front: it jumps on the kicks.")
crowd = [(CROWD[0], CROWD[1] + 6, 240, 6)] + [(CROWD[0] + 6 + 18 * i, CROWD[1] - (3 if i % 3 == 1 else 0), 9, 6 + (3 if i % 3 == 1 else 0)) for i in range(13)]
panel.node(CROWD_NODE, outline(crowd), (CX, CROWD[1] + 12), FAINT)

panel.note("What flies off a hit.")
plus = outline([(-1.5, -4.5, 3, 9), (-4.5, -1.5, 9, 3)], 1.5)
for k in range(SPARKS):
    panel.node(SPARK + k, plus, (0, 0), WHITE, hidden=True)

panel.note("The 24 keys, and the marks over the last one played and under the one selected.")
for i in range(24):
    panel.still(box(KEYS_X + i * KEY_STEP, KEYS_Y, KEY_W, 6), DIM if (i // 6) % 2 == 0 else FAINT)
panel.node(MARK, box(-KEY_W / 2, -3, KEY_W, 6), (0, 0), WHITE, hidden=True)
panel.node(MARK + 1, box(-KEY_W / 2, 0, KEY_W, 3), (0, 0), LIGHT, hidden=True)
panel.note("The name of the last drum played.")
panel.out.append('<text id="drums909_text_0" transform="matrix(1 0 0 1 8 38)" fill="#CBCBCB" font-family="UniversNextPro-Light" font-size="13px">-</text>')

# Shades: a piece at rest, ringing, and just struck.
palette = [(BLACK, 0.5), (MID, 0.5), (LIGHT, 0.5), (WHITE, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

# Where the sparks of each piece's hits fly from.
SPARK_AT = {"kick": (SPEAKERS[0], 114), "snare": (CX, 72), "hat": (CX, 72), "tom": (CX, PADS[1]), "ride": (LAMPS[1], LAMP_Y + 9), "crash": (LAMPS[0], LAMP_Y + 9)}
cut = lambda values: ", ".join(str(v) for v in values)
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace drums909 {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned cone = {CONE}, strobe = {STROBE_NODE}, pads = {PADS_NODE}, ride = {RIDE_NODE}, crash = {CRASH_NODE}, laser = {LASER};
const unsigned phones = {PHONES}, body = {BODY}, shades = {SHADES}, crowd = {CROWD_NODE}, spark = {SPARK}, mark = {MARK}, select = {MARK + 1};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, spark_count = {SPARKS};

// The pieces, as tables.h numbers them.
enum Piece {{ {", ".join("piece_" + p for p in PIECES)}, piece_count }};
// Where things are, px.
const i32 centre_x = {CX}, feet_y = {FEET[1]}, crowd_y = {CROWD[1] + 12};
const i32 cone_x[2] = {{{SPEAKERS[0]}, {SPEAKERS[1]}}}, cone_y = {CONE_Y};
const i32 strobe_y = {STROBE[1]}, pads_y = {PADS[1]}, lamp_y = {LAMP_Y}, ride_x = {LAMPS[1]}, crash_x = {LAMPS[0]};
const i32 emitter_x = {EMITTER[0]}, emitter_y = {EMITTER[1]};
// The beams' turns either side of straight down, as cosine and sine, Q10.
const unsigned beam_count = {len(BEAM_ANGLES)};
const i32 beam_cos[beam_count] = {{{cut(round(1024 * math.cos(math.radians(a))) for a in BEAM_ANGLES)}}};
const i32 beam_sin[beam_count] = {{{cut(round(1024 * math.sin(math.radians(a))) for a in BEAM_ANGLES)}}};
// Where each piece's sparks fly from.
const i32 spark_x[piece_count] = {{{cut(SPARK_AT[p][0] for p in PIECES)}}}, spark_y[piece_count] = {{{cut(SPARK_AT[p][1] for p in PIECES)}}};
// The keys.
const i32 keys_x = {KEYS_X + KEY_W // 2}, keys_y = {KEYS_Y + 3}, key_step = {KEY_STEP};
}}
}}
""")

(ROOT / "tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py: edit that and run it again.
#include "drumkit.h"

namespace drums909 {{
{sounds_h("drums909", SOUNDS, PIECES)}
{sine_table_h("drums909")}}}
""")
print(f"{NODES} nodes, {side_dots} dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
