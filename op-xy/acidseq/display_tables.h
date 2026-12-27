#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace acidseq {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned map = 0, mark = 64, here = 67, platform = 68, link = 110, post = 124, stilts = 138, water = 152, cursor = 166;
const unsigned body = 167, eye_open = 168, eye_shut = 170;
const unsigned node_count = 172, text_count = 9, palette_count = 4;
// Palette: a plain step, an accent, a step of the map that is not in the picture, Clawd's orange.
const unsigned shade_plain = 0, shade_accent = 1, shade_far = 2, shade_orange = 3;

// Places, px.
const i32 slots = 14, pitch = 38, home_x = 166, long_width = 30, thick = 6;
const i32 floor_y = 198, low_y = 188, spread = 74, post_y = 80;
const i32 map_x = 16, map_wide = 448, map_low = 62, map_spread = 16, map_floor = 68;
const i32 name_y = 12, value_y = 31, line_y = 214, text_x = 5, text_step = 120;
}
}
