#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace bass808 {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned header = 0, ring = 8, arc = 14, cone = 26, phones = 27;
const unsigned body = 28, eye_open = 29, eye_shut = 31, spark = 33;
const unsigned node_count = 35, palette_count = 7, wave_count = 6;

// Places, px.
const i32 centre_x = 240, floor_y = 184, feet_y = 172;
const i32 ring_radius = 60, arc_radius = 170;
}
}
