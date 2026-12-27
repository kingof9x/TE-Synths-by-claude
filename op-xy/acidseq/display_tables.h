#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace acidseq {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned platform = 0, link = 48, cursor = 64, chosen = 65, playing = 66;
const unsigned body = 67, eye_open = 68, eye_shut = 70;
const unsigned node_count = 72, text_count = 9, palette_count = 4;
// Palette: a plain step, an accent, a step the line doesn't reach, Clawd's orange.
const unsigned shade_plain = 0, shade_accent = 1, shade_dim = 2, shade_orange = 3;

// Places, px.
const i32 column_x = 16, column_width = 28, inset = 3, long_width = 22;
const i32 floor_y = 198, zero_y = 150, px_per_semitone = 3, top_y = 72;
const i32 key_x = 48, key_width = 16, key_y = 44, key_gap = 4;
const i32 name_y = 12, value_y = 31, line_y = 214, text_x = 5, text_step = 120;
}
}
