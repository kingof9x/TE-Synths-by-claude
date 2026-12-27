#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace syncdelay {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned body = 0, eye_open = 1, eye_shut = 3, clap = 5, echo = 7;
const unsigned node_count = 13, palette_count = 6, echo_count = 6;

// Places, px.
const i32 feet_x = 72, feet_y = 196, row_x = 172, row_y = 150, side = 30;
}
}
