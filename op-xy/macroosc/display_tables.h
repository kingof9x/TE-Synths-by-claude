#pragma once
// Written by tools/make_panel.py with panel.svg.fragment: edit that and run it again.
#include <opxy/core/Types.hpp>

namespace macroosc {
namespace screen {
// Node numbers, as the artwork names them. The waves (two a wheel) and the two cables are also the frame's paths.
const unsigned wave = 0, cord = 4, header = 6, rigid = 14, parts = 11, flower = 36, light = 40;
const unsigned body = 44, eye_open = 45, eye_shut = 47, eye_happy = 49, node_count = 51;
const unsigned second_part[2] = {4, 9}, shades = 5;     // the second waves among a wheel's parts, and theirs
// Places, px.
const int centre_x = 240, feet_y = 196, middle_x = 80, middle_y = 115;
// The left wheel's first wave at rest about the wheel's middle, Q8 px, and outwards from it, one px long, Q8. The other
// paisley's is the same turned by half a turn.
const unsigned samples = 40;
const opxy::i16 wave_at[samples][2] = {{-7702, 8938}, {-5762, 9208}, {-4009, 9172}, {-2404, 8861}, {-1034, 8328}, {308, 7592}, {1277, 6888}, {2031, 6089}, {2827, 5038}, {3325, 4288}, {3662, 3517}, {3967, 2475}, {4179, 1732}, {4256, 1025}, {4219, 338}, {4263, -644}, {4581, -1573}, {5149, -2376}, {5920, -2986}, {6832, -3354}, {7810, -3450}, {8775, -3267}, {9650, -2819}, {10364, -2143}, {10858, -1293}, {11092, -338}, {11122, 1468}, {10856, 3274}, {10310, 4997}, {9640, 6446}, {8582, 8060}, {7255, 9495}, {5935, 10579}, {4159, 11661}, {2196, 12437}, {262, 12892}, {-1978, 13087}, {-4239, 12889}, {-6505, 12290}, {-8659, 11327}};
const opxy::i16 wave_out[samples][2] = {{95, -238}, {60, -249}, {16, -256}, {-26, -255}, {-70, -246}, {-93, -239}, {-132, -219}, {-168, -193}, {-180, -182}, {-208, -149}, {-230, -113}, {-238, -95}, {-249, -58}, {-255, -16}, {-255, 25}, {-252, -48}, {-228, -117}, {-186, -176}, {-129, -221}, {-61, -249}, {11, -256}, {83, -242}, {148, -209}, {201, -159}, {237, -96}, {255, -25}, {255, 16}, {249, 58}, {238, 95}, {230, 113}, {208, 149}, {180, 182}, {168, 193}, {132, 219}, {93, 239}, {70, 246}, {26, 255}, {-16, 256}, {-60, 249}, {-95, 238}};
// The left cable at rest, from the wheel to Clawd's hand, Q4 px on the screen; the middle it is drawn about, px; its half thickness, Q10.
const unsigned cord_points = 20;
const opxy::i16 cord_at[cord_points][2] = {{2512, 1744}, {2554, 1767}, {2596, 1807}, {2638, 1861}, {2680, 1928}, {2723, 2006}, {2765, 2091}, {2807, 2181}, {2849, 2275}, {2891, 2369}, {2933, 2462}, {2975, 2553}, {3017, 2638}, {3059, 2715}, {3101, 2784}, {3144, 2842}, {3186, 2887}, {3228, 2917}, {3270, 2932}, {3312, 2928}};
const int cord_half = 614, cord_x = 182, cord_y = 140;
// The way of a light round the lace, about the left wheel's middle, px, and the heads the flowers sit in, Q4 px.
const signed char rim[32][2] = {{73, 0}, {71, 14}, {67, 28}, {60, 40}, {51, 51}, {40, 60}, {28, 67}, {14, 71}, {0, 73}, {-14, 71}, {-28, 67}, {-40, 60}, {-51, 51}, {-60, 40}, {-67, 28}, {-71, 14}, {-73, 0}, {-71, -14}, {-67, -28}, {-60, -40}, {-51, -51}, {-40, -60}, {-28, -67}, {-14, -71}, {0, -73}, {14, -71}, {28, -67}, {40, -60}, {51, -51}, {60, -40}, {67, -28}, {71, -14}};
const int heart_x = 478, heart_y = 0;
}
}
