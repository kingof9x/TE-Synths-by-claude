#pragma once
// Stretch: what one voice remembers between blocks.
#include <opxy/sample.hpp>
#include <opxy/sample_engine.hpp>
#include <opxy/music/Pitch.hpp>

namespace stretch {
struct Voice {
    opxy::SampleView sample;
    opxy::u32 rate_q16;          // the file's frames per output frame, Q16
    opxy::i32 play;              // play position in the sample, frames
    opxy::u32 play_fraction;     // and its 16-bit fraction
    opxy::i32 grain[2];          // the two grains' read positions
    opxy::u32 grain_fraction[2];
    opxy::u32 window;            // window phase of grain 0; grain 1 is half a window on
    opxy::u8 fresh, on, ending, done[2];
};
}
