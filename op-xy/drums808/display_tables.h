#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace drums808 {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned kick = 0, snare = 1, tom = 2, hat_top = 3, hat_bottom = 4, cymbal = 5, bell = 6;
const unsigned stick = 7, body = 9, eye_open = 10, eye_shut = 12, spark = 14, mark = 18, select = 19;
const unsigned node_count = 20, palette_count = 4, spark_count = 4;

// The pieces, as tables.h numbers them, and each one's first node and its pivot, px.
enum Piece { piece_kick, piece_snare, piece_hat, piece_tom, piece_bell, piece_cymbal, piece_count };
const unsigned piece_node[piece_count] = {kick, snare, hat_bottom, tom, bell, cymbal};
const i32 piece_x[piece_count] = {240, 174, 108, 306, 318, 372};
const i32 piece_y[piece_count] = {156, 150, 117, 150, 127, 107};
// A hit: the hand that strikes (2: none, the kick has a pedal), where, and the stick's turn (cosine, sine) and stretch, Q10.
const unsigned strike_hand[piece_count] = {2, 0, 0, 1, 1, 1};
const i32 strike_x[piece_count] = {240, 174, 120, 306, 312, 357}, strike_y[piece_count] = {123, 150, 114, 150, 118, 104};
const i32 strike_cos[piece_count] = {1024, -839, 82, -839, 76, 222}, strike_sin[piece_count] = {0, -587, -1021, 587, 1021, 1000};
const i32 strike_scale[piece_count] = {1024, 937, 1926, 937, 693, 1888};
// The hands, and a resting stick's turn.
const i32 centre_x = 240, feet_y = 150, hand_dx = 45, hand_y = 120;
const i32 rest_cos[2] = {839, 839}, rest_sin[2] = {-587, 587};
// The keys.
const i32 keys_x = 67, keys_y = 205, key_step = 15;
}
}
