#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace tapeecho {
namespace screen {
using opxy::i32;

// Node numbers, as the artwork names them.
const unsigned haze = 0, spool = 1, spoke = 3, flash = 5, body = 9, eye_open = 10, eye_shut = 12, phones = 14;
const unsigned loop = 15, tape = 20, bulge = 21, scrap = 25;
const unsigned node_count = 29, palette_count = 10, row_count = 5, bulge_count = 4, scrap_count = 4;
const unsigned row_node[5] = {19, 7, 8, 17, 18};
const unsigned mark_shade = 6, mark_shades = 4;

// Places, px.
const i32 heap_x = 304, ground = 212, lift = 17, slot_x = 136, slot_y = 132, flight_length = 152, haze_y = 122;
const i32 spool_x[2] = {44, 102}, spool_y = 100;

// The way of a sound: along the flight from the slot, then along each coil, in 16 steps.
const i32 steps = 16;
const opxy::i16 flight[17][2] = {{0, 0}, {10, -10}, {19, -17}, {28, -24}, {38, -32}, {48, -39}, {57, -45}, {66, -48}, {76, -48}, {86, -44}, {95, -39}, {104, -34}, {114, -30}, {124, -25}, {133, -20}, {142, -11}, {152, 0}};
const opxy::i16 coil[5][17][2] = {
    {{-131, -1}, {-138, 13}, {-146, 1}, {-99, -17}, {-52, -7}, {-59, 7}, {-67, -6}, {-20, -21}, {27, -8}, {20, 5}, {12, -8}, {59, -19}, {106, -3}, {99, 9}, {91, -4}, {138, -13}, {185, 6}},
    {{136, 17}, {147, 9}, {107, -11}, {62, -6}, {66, 8}, {77, -2}, {38, -18}, {-8, -9}, {-3, 5}, {8, -6}, {-32, -18}, {-77, -5}, {-73, 8}, {-62, -3}, {-101, -12}, {-147, 6}, {-142, 18}},
    {{-142, 13}, {-108, -5}, {-70, -7}, {-57, 4}, {-66, 9}, {-68, 0}, {-42, -14}, {-1, -15}, {22, -3}, {18, 5}, {10, -1}, {27, -12}, {66, -12}, {98, 3}, {102, 14}, {91, 11}, {98, 1}},
    {{109, 7}, {73, -3}, {56, 4}, {63, 11}, {70, 7}, {53, -8}, {17, -15}, {-8, -6}, {-8, 3}, {2, 1}, {-6, -10}, {-38, -13}, {-70, -1}, {-78, 12}, {-68, 12}, {-67, 2}, {-93, 1}},
    {{-66, 13}, {-74, 21}, {-80, 18}, {-63, 0}, {-32, -10}, {-12, -4}, {-15, 4}, {-25, 2}, {-16, -9}, {13, -14}, {39, -3}, {42, 8}, {32, 6}, {32, -3}, {56, -4}, {87, 14}, {98, 31}}
};
}
}
