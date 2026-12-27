#!/usr/bin/env python3
"""Writes panel.svg.fragment (the Clawd screen's artwork), display_tables.h (the same
places and numbers for display.cpp) and tables.h (the kit's sounds). Run it after
changing a number here, and commit all three:

    python3 tools/make_panel.py

The picture: Clawd behind a drum kit, a stick in each hand. The kick is in the middle,
the snare and the hat to the left, the tom, the cowbell and the cymbal to the right.
The piece a key plays lights up and a stick comes down on it.
"""
import math
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "tools"))
from pixelart import BLACK, WHITE, LIGHT, GREY, MID, DIM, FAINT, CLAWD, Panel, box, dots, fmt, outline  # noqa: E402
from clawd_art import clawd, oval_boxes, sine_table_h  # noqa: E402
from drumkit_tables import TONE, METAL, BELL, CLAP, OPENS, sounds_h  # noqa: E402

# --- The kit's sounds: one a key, from the lowest key (F) up ---------------------
PIECES = ["kick", "snare", "hat", "tom", "bell", "cymbal"]
HAT = 1
SOUNDS = [
    # kind, choke, piece, f1, f2, decay, pitch depth, pitch ms, noise, noise ms, level, name
    (TONE, 0, "kick", 48, 0, 220, 384, 12, 6000, 3, 32767, "kick"),
    (TONE, 0, "kick", 44, 0, 600, 300, 14, 4000, 3, 32767, "kick lng"),
    (TONE, 0, "snare", 180, 330, 70, 60, 10, 22000, 90, 26000, "snare"),
    (TONE, 0, "snare", 455, 1667, 8, 0, 0, 8000, 4, 26000, "rim shot"),
    (TONE, 0, "snare", 210, 370, 45, 60, 8, 26000, 55, 26000, "snare tt"),
    (CLAP, 0, "snare", 0, 0, 90, 0, 0, 0, 0, 30000, "clap"),
    (TONE, 0, "tom", 90, 0, 180, 100, 40, 3000, 30, 30000, "tom low"),
    (METAL, HAT, "hat", 3000, 0, 22, 0, 0, 6000, 0, 20000, "hat cl"),
    (TONE, 0, "tom", 130, 0, 150, 100, 35, 3000, 30, 30000, "tom mid"),
    (METAL, HAT | OPENS, "hat", 3000, 0, 260, 0, 0, 6000, 0, 20000, "hat open"),
    (TONE, 0, "tom", 185, 0, 120, 100, 30, 3000, 30, 30000, "tom high"),
    (METAL, 0, "cymbal", 1500, 0, 900, 0, 0, 5000, 0, 18000, "cymbal"),
    (TONE, 0, "tom", 175, 0, 110, 30, 20, 0, 0, 28000, "conga lo"),
    (BELL, 0, "bell", 540, 800, 120, 0, 0, 0, 0, 26000, "cowbell"),
    (TONE, 0, "tom", 260, 0, 90, 30, 20, 0, 0, 28000, "conga md"),
    (TONE, 0, "bell", 2500, 0, 12, 0, 0, 0, 0, 24000, "claves"),
    (TONE, 0, "tom", 390, 0, 70, 30, 20, 0, 0, 28000, "conga hi"),
    (TONE, 0, "bell", 0, 0, 1, 0, 0, 20000, 14, 30000, "maracas"),
    (TONE, 0, "kick", 55, 0, 120, 600, 8, 12000, 4, 32767, "kick hrd"),
    (METAL, HAT, "hat", 3000, 0, 45, 0, 0, 6000, 0, 18000, "hat ped"),
    (TONE, 0, "tom", 70, 0, 240, 100, 45, 3000, 30, 30000, "tom flr"),
    (METAL, HAT | OPENS, "hat", 3000, 0, 500, 0, 0, 6000, 0, 20000, "hat long"),
    (CLAP, 0, "snare", 0, 0, 40, 0, 0, 0, 0, 30000, "clap sht"),
    (METAL, 0, "cymbal", 3000, 0, 400, 0, 0, 8000, 0, 18000, "cymb sht"),
]

# --- The picture -----------------------------------------------------------------
CX, FLOOR = 240, 192
S = 6
FEET = (CX, 150)                  # Clawd's legs are behind the kick
KICK = (CX, 156)
SNARE, TOM = (150, 150, 48, 21), (282, 150, 48, 21)   # x, y, width, height
HAT_X, HAT_Y, CYMBAL_X, CYMBAL_Y = 108, 117, 372, 104
BELL_AT = (318, 112)
HANDS = ((CX - 7 * S - 3, 120), (CX + 7 * S + 3, 120))
STICK = 40                        # a stick as drawn, px: the screen scales it up to twice this
KEYS_X, KEYS_Y, KEY_W, KEY_STEP = 61, 202, 12, 15

# Node numbers.
KICK_NODE, SNARE_NODE, TOM_NODE, HAT_TOP, HAT_BOTTOM, CYMBAL_NODE, BELL_NODE = range(7)
STICKS = 7
BODY = 9                          # the body, two open eyes, two shut
SPARK = BODY + 5
SPARKS = 4
MARK = SPARK + SPARKS             # over the key last played, then under the key selected
NODES = MARK + 2

panel = Panel("drums808")
panel.note("Scenery: still halftone dots either side, the floor, and the stands.")
side_dots = dots(panel, 28, 188, lambda x, y: 0.3 + 0.4 * (abs(x - CX) > 220) if abs(x - CX) > 190 and (x // 8 + y // 8) % 2 == 0 else 0, step=8)
panel.still(box(40, FLOOR, 400, 2), DIM)
for x, top in ((HAT_X, HAT_Y), (CYMBAL_X, CYMBAL_Y)):
    panel.still(box(x - 1.5, top, 3, FLOOR - top), DIM)
    panel.still(box(x - 12, FLOOR - 3, 24, 3), DIM)
for x, y, w, h in (SNARE, TOM):
    panel.still(box(x + w / 2 - 1.5, y + h, 3, FLOOR - y - h), DIM)
panel.still(box(BELL_AT[0] - 1.5, BELL_AT[1] + 15, 3, TOM[1] - BELL_AT[1] - 15), DIM)

panel.note("Clawd behind the kit: the body and the eyes share the pivot at the feet.")
assert clawd(panel, BODY, FEET, S, legs=False) == SPARK

panel.note("The pieces: each is a node that lights when a key plays it, with still detail on top.")
panel.node(HAT_BOTTOM, box(HAT_X - 21, HAT_Y + 3, 42, 3), (HAT_X, HAT_Y), MID)
panel.node(HAT_TOP, outline([(HAT_X - 21, HAT_Y - 3, 42, 3), (HAT_X - 3, HAT_Y - 6, 6, 3)]), (HAT_X, HAT_Y), MID)
panel.node(CYMBAL_NODE, outline([(CYMBAL_X - 27, CYMBAL_Y, 54, 3), (CYMBAL_X - 6, CYMBAL_Y - 3, 12, 3)]), (CYMBAL_X, CYMBAL_Y + 3), MID)
bx, by = BELL_AT
panel.node(BELL_NODE, outline([(bx - 6, by, 12, 3), (bx - 9, by + 3, 18, 6), (bx - 12, by + 9, 24, 6)]), (bx, by + 15), MID)
for node, (x, y, w, h) in ((SNARE_NODE, SNARE), (TOM_NODE, TOM)):
    panel.node(node, box(x, y, w, h), (x + w // 2, y), MID)
    panel.still(box(x, y + 3, w, h - 6), FAINT)
    for i in range(6, w - 3, 9):
        panel.still(box(x + i, y + 6, 3, h - 12), BLACK)
panel.node(KICK_NODE, outline([(x + KICK[0], y + KICK[1], w, h) for x, y, w, h in oval_boxes(33, 33)]), KICK, MID)
panel.still(outline([(x + KICK[0], y + KICK[1], w, h) for x, y, w, h in oval_boxes(27, 27)]), BLACK)
panel.note("808, on the kick's skin.")
DIGITS = {"8": ["111", "101", "111", "101", "111"], "0": ["111", "101", "101", "101", "111"], "9": ["111", "101", "111", "001", "111"]}
for k, digit in enumerate("808"):
    x0, y0 = KICK[0] - 16.5 + k * 12, KICK[1] - 7.5
    panel.still(box(x0, y0, 9, 15), GREY)
    for r, row in enumerate(DIGITS[digit]):
        for c, on in enumerate(row):
            if on == "0":
                panel.still(box(x0 + 3 * c, y0 + 3 * r, 3, 3), BLACK)

panel.note("The sticks: drawn pointing up from the hand; display.cpp turns and stretches them onto the piece.")
for k in range(2):
    panel.node(STICKS + k, box(-1.5, -STICK, 3, STICK), (0, 0), WHITE, hidden=True)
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
panel.out.append('<text id="drums808_text_0" transform="matrix(1 0 0 1 8 38)" fill="#CBCBCB" font-family="UniversNextPro-Light" font-size="13px">-</text>')

# Shades: a piece at rest, ringing, and just struck.
palette = [(BLACK, 0.5), (MID, 0.5), (LIGHT, 0.5), (WHITE, 0.5)]
panel.palette(palette)
assert len(panel.nodes) == NODES, (len(panel.nodes), NODES)
(ROOT / "panel.svg.fragment").write_text(panel.text())

# Where each piece is struck, which hand strikes it, and the stick's turn and stretch to reach it.
TARGETS = {"kick": None, "snare": (0, (SNARE[0] + 24, SNARE[1])), "hat": (0, (HAT_X + 12, HAT_Y - 3)), "tom": (1, (TOM[0] + 24, TOM[1])),
           "bell": (1, (BELL_AT[0] - 6, BELL_AT[1] + 6)), "cymbal": (1, (CYMBAL_X - 15, CYMBAL_Y))}
strike = []
for piece in PIECES:
    if TARGETS[piece] is None:
        strike.append((2, KICK[0], KICK[1] - 33, 1024, 0, 1024))
        continue
    hand, (tx, ty) = TARGETS[piece]
    dx, dy = tx - HANDS[hand][0], ty - HANDS[hand][1]
    reach = math.hypot(dx, dy)
    angle = math.atan2(dx, -dy)                                      # clockwise from straight up
    strike.append((hand, tx, ty, round(1024 * math.cos(angle)), round(1024 * math.sin(angle)), round(1024 * min(2.0, reach / STICK))))
cut = lambda values: ", ".join(str(v) for v in values)
rest = [(round(1024 * math.cos(math.radians(a))), round(1024 * math.sin(math.radians(a)))) for a in (-35, 35)]
(ROOT / "display_tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace drums808 {{
namespace screen {{
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned kick = {KICK_NODE}, snare = {SNARE_NODE}, tom = {TOM_NODE}, hat_top = {HAT_TOP}, hat_bottom = {HAT_BOTTOM}, cymbal = {CYMBAL_NODE}, bell = {BELL_NODE};
const unsigned stick = {STICKS}, body = {BODY}, eye_open = {BODY + 1}, eye_shut = {BODY + 3}, spark = {SPARK}, mark = {MARK}, select = {MARK + 1};
const unsigned node_count = {NODES}, palette_count = {len(palette)}, spark_count = {SPARKS};

// The pieces, as tables.h numbers them, and each one's first node and its pivot, px.
enum Piece {{ {", ".join("piece_" + p for p in PIECES)}, piece_count }};
const unsigned piece_node[piece_count] = {{kick, snare, hat_bottom, tom, bell, cymbal}};
const i32 piece_x[piece_count] = {{{cut(fmt(v) for v in (KICK[0], SNARE[0] + 24, HAT_X, TOM[0] + 24, BELL_AT[0], CYMBAL_X))}}};
const i32 piece_y[piece_count] = {{{cut((KICK[1], SNARE[1], HAT_Y, TOM[1], BELL_AT[1] + 15, CYMBAL_Y + 3))}}};
// A hit: the hand that strikes (2: none, the kick has a pedal), where, and the stick's turn (cosine, sine) and stretch, Q10.
const unsigned strike_hand[piece_count] = {{{cut(s[0] for s in strike)}}};
const i32 strike_x[piece_count] = {{{cut(fmt(s[1]) for s in strike)}}}, strike_y[piece_count] = {{{cut(fmt(s[2]) for s in strike)}}};
const i32 strike_cos[piece_count] = {{{cut(s[3] for s in strike)}}}, strike_sin[piece_count] = {{{cut(s[4] for s in strike)}}};
const i32 strike_scale[piece_count] = {{{cut(s[5] for s in strike)}}};
// The hands, and a resting stick's turn.
const i32 centre_x = {CX}, feet_y = {FEET[1]}, hand_dx = {HANDS[1][0] - CX}, hand_y = {HANDS[0][1]};
const i32 rest_cos[2] = {{{rest[0][0]}, {rest[1][0]}}}, rest_sin[2] = {{{rest[0][1]}, {rest[1][1]}}};
// The keys.
const i32 keys_x = {KEYS_X + KEY_W // 2}, keys_y = {KEYS_Y + 3}, key_step = {KEY_STEP};
}}
}}
""")

(ROOT / "tables.h").write_text(f"""#pragma once
// Written by tools/make_panel.py: edit that and run it again.
#include "drumkit.h"

namespace drums808 {{
{sounds_h("drums808", SOUNDS, PIECES)}
{sine_table_h("drums808")}}}
""")
print(f"{NODES} nodes, {side_dots} dots, {(ROOT / 'panel.svg.fragment').stat().st_size} bytes")
