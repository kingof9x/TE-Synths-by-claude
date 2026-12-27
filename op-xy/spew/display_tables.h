#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace spew {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned frame = 0, puff = 8, gone = 12, landing = 18, trail = 30, solid = 36, hollow = 56, spark = 76, streak = 96, small = 116, bar = 136, shade = 144, band = 154, body = 164, tail = 165, tongue = 166, jaw = 167, nose = 168, bolt = 169, shut = 171;
const unsigned node_count = 173, palette_count = 15;
const unsigned place_count = 20, ghost_count = 6, frame_count = 8, bar_count = 8, puff_count = 4, band_count = 10;

// Shades: the thin ones paint what is solid, the line ones what is hollow.
const unsigned orange = 0, white = 1, light = 2, grey = 3, dark = 4, middle = 5, line_orange = 6, line_white = 7, line_light = 8, line_grey = 9, line_dark = 10, line_middle = 11, fine_light = 12, fine_grey = 13, fine_dark = 14;

// Places and sizes, px.
const i32 wide = 480, top = 40, bottom = 218, mouth = 204, clawd = 13, block = 8;
}
}
