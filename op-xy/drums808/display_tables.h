#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace drums808 {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned hat_top = 3;
const unsigned stick = 15, body = 17, eye_open = 18, eye_shut = 20, spark = 22, mark = 26, select = 27;
const unsigned node_count = 28, palette_count = 4, spark_count = 4;

// The pieces, as tables.h numbers them, and each one's node (node_count: none) and its pivot, px.
enum Piece { piece_kick, piece_snare, piece_rim, piece_clap, piece_hat, piece_low_tom, piece_mid_tom, piece_high_tom, piece_low_conga, piece_mid_conga, piece_high_conga, piece_bell, piece_claves, piece_maracas, piece_cymbal, piece_count };
const unsigned piece_node[piece_count] = {0, 1, 2, 28, 4, 9, 10, 11, 12, 13, 14, 6, 7, 8, 5};
const i32 piece_x[piece_count] = {240, 165, 190, 0, 116, 317, 344, 306, 382, 414, 446, 156, 38, 76, 402};
const i32 piece_y[piece_count] = {156, 156, 156, 0, 117, 156, 134, 130, 150, 148, 146, 139, 164, 152, 107};
// A hit: the hand that strikes (2: none, the kick has a pedal and the clap both), where, and the stick's turn (cosine, sine) and stretch, Q10.
const unsigned strike_hand[piece_count] = {2, 0, 0, 2, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1};
const i32 strike_x[piece_count] = {240, 166, 188, 240, 116, 316, 344, 306, 382, 414, 446, 156, 38, 76, 402}, strike_y[piece_count] = {150, 155, 153, 84, 114, 155, 133, 129, 149, 147, 145, 124, 158, 146, 104};
const i32 strike_cos[piece_count] = {1024, -789, -1002, 1024, 156, -767, -324, -403, -611, -583, -553, -104, -715, -568, 389}, strike_sin[piece_count] = {0, -653, -212, 0, -1012, 679, 971, 941, 822, 842, 862, -1019, -733, -852, 947};
const i32 strike_scale[piece_count] = {1024, 1164, 864, 1024, 1010, 1197, 1052, 585, 1244, 1214, 1186, 1004, 1394, 1200, 1079};
const i32 strike_go[piece_count] = {0, 0, 0, 0, -40, 0, 20, 0, 58, 90, 122, 0, -118, -80, 78};          // how far Clawd stands from the middle for it, px
const i32 clap_cos[2] = {591, 591}, clap_sin[2] = {837, -837}, clap_scale = 1598;
// The hands, and a resting stick's turn.
const i32 centre_x = 240, feet_y = 150, hand_dx = 45, hand_y = 120;
const i32 rest_cos[2] = {839, 839}, rest_sin[2] = {-587, 587};
// The keys.
const i32 keys_x = 67, keys_y = 205, key_step = 15;
}
}
