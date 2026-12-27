#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace syncdelay {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them. The walls' parts are two each: the left wall's, then the right wall's.
const unsigned glow = 0, curtain = 2, rim = 8, arc = 10, body = 18, eye_open = 19, eye_shut = 21;
const unsigned mouth = 23, shout = 24, call = 25;
const unsigned node_count = 27, palette_count = 8, voice_count = 4, call_count = 2;
const unsigned shade_count = 6, shade_clawd = 6, shade_rest = 7;

// Places, px.
const i32 middle = 240, feet_x = 240, feet_y = 184, narrow = 84, wide = 180, voice_y = 152;
}
}
