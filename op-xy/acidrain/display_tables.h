#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/types.hpp>

namespace acidrain {
namespace screen {
using opxy::i32;
using opxy::u16;
using opxy::u8;

// Node numbers, as the artwork names them.
const unsigned header = 0, ring = 8, rain = 32, body = 60;
const unsigned eye_open = 61, eye_shut = 63, eye_bolt = 65, lightning = 67;
const unsigned node_count = 68, palette_count = 9;
const unsigned ring_count = 6, ring_parts = 4, drop_count = 28;

// Places, px.
const i32 centre_x = 240, feet_y = 166, water_y = 178;
const i32 ring_y = 192, ring_radius = 48;   // where rings land, and a ring's radius as drawn
const i32 umbrella_left = 183, umbrella_right = 303, umbrella_top = 67;
const i32 rain_top = 46, row_step = 8, rows = 26, rows_shown = 16;

// Each drop: its column (px), how long it stays on a row (Q10 s) and the row it starts on.
const u16 drop_x[28] = {72, 294, 48, 270, 24, 246, 468, 222, 444, 198, 420, 174, 396, 150, 372, 126, 348, 102, 324, 78, 300, 54, 276, 30, 252, 6, 228, 450};
const u8 drop_period[28] = {87, 70, 87, 61, 80, 79, 84, 73, 68, 74, 94, 64, 70, 86, 93, 102, 93, 78, 81, 85, 68, 89, 89, 101, 71, 77, 89, 90};
const u8 drop_start[28] = {4, 0, 20, 1, 15, 6, 14, 13, 10, 4, 16, 18, 7, 25, 21, 10, 18, 3, 15, 14, 18, 23, 10, 21, 16, 0, 9, 2};
// A drop's lean for 0..8 px sideways a row: the turn's cosine and sine, Q10.
const i32 lean_cos[9] = {1024, 1016, 993, 959, 916, 868, 819, 771, 724};
const i32 lean_sin[9] = {0, 127, 248, 360, 458, 543, 614, 674, 724};

// 2^(i / 32), Q14: for the captions.
const i32 exp2[33] = {16384, 16743, 17109, 17484, 17867, 18258, 18658, 19066, 19484, 19911, 20347, 20792, 21247, 21713, 22188, 22674, 23170, 23678, 24196, 24726, 25268, 25821, 26386, 26964, 27554, 28158, 28774, 29405, 30048, 30706, 31379, 32066, 32768};
}
}
