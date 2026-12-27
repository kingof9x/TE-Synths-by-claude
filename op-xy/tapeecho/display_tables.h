#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned body = 0, eye_open = 1, eye_shut = 3, phones = 5, reel = 6, tape = 8;
const unsigned flash = 9, mark = 10;
const unsigned node_count = 14, palette_count = 7, mark_count = 4;
const unsigned tape_shade = 0, tape_shades = 4, mark_shade = 4, mark_shades = 3;

// Places, px.
const i32 feet_x = 78, feet_y = 196, tape_y = 174, rec_x = 258, play_x = 408;
const i32 reel_x[2] = {270, 396}, reel_y = 102;
}
}
