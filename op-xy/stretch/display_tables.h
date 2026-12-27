#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace stretch {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them. The waveform's outlines are also the frame's paths.
const unsigned wave = 0, header = 4, mark = 12, rope = 14, body = 26, eye_open = 27, eye_shut = 29;
const unsigned node_count = 31, path_count = 4, edge = 25, dashes = 6, message = 16;

// The waveform: its left edge, width, zero line and half height, px; a bin's width and an outline's, Q10 px.
const i32 wave_x = 24, wave_width = 432, wave_mid = 82, wave_half = 36;
const i32 bin_width = 4608, path_width = 110592;
// The markers, the floor and Clawd: half the body's width with its arms, and the rope's height.
const i32 mark_y = 111, floor_y = 196, reach = 35, rope_y = 171;
}
}
