#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace blot {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned header = 0, round_lobe = 8, square_lobe = 16, spike = 24, drip = 30, droplet = 33;
const unsigned body = 41, eye_open = 42, eye_shut = 44, beret = 46, brush = 47;
const unsigned node_count = 48, palette_count = 4;
const unsigned pair_count = 4, spike_count = 6, drip_count = 3, droplet_count = 8;

// Places, px.
const i32 feet_x = 102, feet_y = 198, fold_x = 336, middle_y = 122;
const i32 lobe_rx = 24, lobe_ry = 12;
const i32 pair_row[4] = {-39, -13, 13, 39};       // each pair's height about the middle, at the blot's drawn size
const i32 pair_share[4] = {56, 100, 76, 92};    // each pair's size, percent
// The droplets' ways out: cosine and sine, Q10.
const i32 droplet_cos[8] = {946, 392, -392, -946, -946, -392, 392, 946};
const i32 droplet_sin[8] = {392, 946, 946, 392, -392, -946, -946, -392};
}
}
