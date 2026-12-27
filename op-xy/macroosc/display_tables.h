#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.

namespace macroosc {
namespace screen {
// Node numbers, as the artwork names them. The waves are also the frame's paths: left, right, then the second ones.
const unsigned wave = 0, header = 4, body = 12;
const unsigned eye_open = 13, eye_shut = 15, eye_happy = 17;
const unsigned seed = 19, seeds = 5, light = 29, lights = 3, dash = 35, dashes = 8;
const unsigned node_count = 43, name_text = 16;
// Places, px.
const int centre_x = 240, feet_y = 148, middle_x = 90, middle_y = 128;
const int name_y = 82, name_size = 36;
// The left wave at rest about its ornament's middle, and outwards from it, one px long: Q10 of the half-size px it is drawn in.
const unsigned samples = 32;
const int wave_at[samples][2] = {{33183, -2392}, {31389, -3890}, {28719, -5192}, {25455, -5599}, {22005, -4643}, {18696, -2205}, {15576, 1513}, {12347, 6090}, {8491, 10940}, {3907, 15182}, {-1029, 18200}, {-6192, 19831}, {-11411, 20006}, {-16482, 18755}, {-21173, 16201}, {-25241, 12547}, {-28449, 8053}, {-30584, 3019}, {-31476, -2247}, {-31012, -7450}, {-29151, -12330}, {-25932, -16683}, {-21474, -20371}, {-15973, -23329}, {-9369, -25628}, {-1604, -26851}, {6854, -26315}, {15182, -23639}, {22433, -19038}, {27902, -13358}, {31410, -7819}, {33281, -3598}};
const int wave_out[samples][2] = {{-733, 715}, {-572, 849}, {-308, 976}, {67, 1022}, {458, 916}, {717, 731}, {826, 605}, {833, 596}, {756, 691}, {623, 812}, {429, 930}, {175, 1009}, {-108, 1018}, {-374, 953}, {-593, 835}, {-764, 682}, {-893, 501}, {-982, 290}, {-1023, 44}, {-998, -228}, {-897, -493}, {-740, -708}, {-566, -853}, {-410, -938}, {-258, -991}, {-55, -1023}, {187, -1007}, {435, -927}, {653, -789}, {812, -624}, {910, -470}, {958, -362}};
// A wave's half thickness, Q10 of the same.
const int wave_half = 512;
// The lace's rings about the left ornament's middle, px; the seeds' middles on the screen, px.
const unsigned lace = 25;
const signed char lace_at[lace][2] = {{54, 49}, {56, 34}, {54, 23}, {52, 21}, {52, 22}, {45, 29}, {32, 44}, {15, 57}, {-4, 64}, {-24, 65}, {-43, 60}, {-60, 50}, {-73, 35}, {-83, 17}, {-87, -2}, {-86, -22}, {-78, -40}, {-65, -56}, {-47, -68}, {-24, -77}, {8, -80}, {44, -68}, {74, -38}, {88, 4}, {83, 43}};
const short seed_at[2 * seeds][2] = {{102, 123}, {77, 149}, {50, 137}, {52, 108}, {89, 96}, {378, 123}, {403, 149}, {430, 137}, {428, 108}, {391, 96}};
}
}
