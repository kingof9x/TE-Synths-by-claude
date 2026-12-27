#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them. The loops, the line and the arc are also the frame's paths.
const unsigned loop = 0, line = 4, arc = 5, haze = 6, ring = 7, spool = 8, spoke = 10, flash = 12, floor = 15;
const unsigned body = 16, eye_open = 17, eye_shut = 19, phones = 21, mark = 22;
const unsigned node_count = 30, palette_count = 10, loop_count = 4, mark_count = 4, points = 32;
const unsigned wound_shade = 3, mark_shade = 6, mark_shades = 4;

// Places, px. The line and the arc are drawn about their own middles.
const i32 feet_x = 304, feet_y = 212, slot_x = 136, in_y = 76, floor_y = 206, floor_end = 326, hand_x = 264, hand_y = 186;
const i32 line_x = 202, line_y = 128, arc_x = 306, arc_y = 166, haze_y = 164, top = 45;
const i32 spool_x[2] = {44, 102}, spool_y = 100;

// The tape along the floor, from the lower head, in 16 steps, px; and once round a loop: sine and 1 - cosine, Q10.
const i32 floor_steps = 16;
const opxy::i16 floor_at[17][2] = {{141, 146}, {150, 155}, {154, 176}, {160, 197}, {174, 206}, {187, 205}, {199, 204}, {212, 205}, {225, 206}, {237, 205}, {250, 204}, {263, 205}, {275, 206}, {288, 206}, {301, 206}, {313, 206}, {326, 206}};
const opxy::i16 round_at[32][2] = {{0, 0}, {200, 20}, {392, 78}, {569, 173}, {724, 300}, {851, 455}, {946, 632}, {1004, 824}, {1024, 1024}, {1004, 1224}, {946, 1416}, {851, 1593}, {724, 1748}, {569, 1875}, {392, 1970}, {200, 2028}, {0, 2048}, {-200, 2028}, {-392, 1970}, {-569, 1875}, {-724, 1748}, {-851, 1593}, {-946, 1416}, {-1004, 1224}, {-1024, 1024}, {-1004, 824}, {-946, 632}, {-851, 455}, {-724, 300}, {-569, 173}, {-392, 78}, {-200, 20}};
}
}
