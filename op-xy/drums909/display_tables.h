#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace drums909 {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned cone = 0, strobe = 2, pads = 3, ride = 4, crash = 5, laser = 6;
const unsigned phones = 8, body = 9, shades = 10, crowd = 11, spark = 12, mark = 16, select = 17;
const unsigned node_count = 18, palette_count = 4, spark_count = 4;

// The pieces, as tables.h numbers them.
enum Piece { piece_kick, piece_snare, piece_hat, piece_tom, piece_ride, piece_crash, piece_count };
// Where things are, px.
const i32 centre_x = 240, feet_y = 153, crowd_y = 192;
const i32 cone_x[2] = {84, 396}, cone_y = 156;
const i32 strobe_y = 24, pads_y = 165, lamp_y = 51, ride_x = 330, crash_x = 150;
const i32 emitter_x = 240, emitter_y = 36;
// The beams' turns either side of straight down, as cosine and sine, Q10.
const unsigned beam_count = 4;
const i32 beam_cos[beam_count] = {949, 828, 658, 449};
const i32 beam_sin[beam_count] = {384, 602, 784, 920};
// Where each piece's sparks fly from.
const i32 spark_x[piece_count] = {84, 240, 240, 240, 330, 150}, spark_y[piece_count] = {114, 72, 72, 165, 60, 60};
// The keys.
const i32 keys_x = 67, keys_y = 205, key_step = 15;
}
}
