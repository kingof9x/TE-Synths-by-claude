#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.

namespace macroosc {
namespace screen {
// Node numbers, as the artwork names them. The strands are also the frame's paths.
const unsigned strand = 0, header = 6, body = 14;
const unsigned eye_open = 15, eye_shut = 17, eye_happy = 19;
const unsigned node_count = 21, name_text = 16;
// Places, px.
const int centre_x = 240, feet_y = 148, braid_y = 118, braid_reach = 40, braid_length = 168;
const int name_y = 82, name_size = 36;
const unsigned samples = 20;
// A strand's half thickness, Q10 of the half-size px it is drawn in.
const int strand_half = 512;
}
}
