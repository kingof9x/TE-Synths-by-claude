#pragma once
#include <opxy/hardware/AudioFormat.hpp>

namespace bass808 {
// One note: a sine whose pitch starts high and drops to the played note.
struct Voice {
    opxy::u32 phase, sub_phase;   // the oscillator and its octave-down sine, 2^32 a cycle
    opxy::i32 amp;                // the decay envelope, Q30
    opxy::i32 pitch_env;          // the punch: 32767 at the start, falling to 0
    opxy::i32 click_env;          // the click's own short envelope, Q15
    opxy::i32 low;                // the tone filter's state
    opxy::u32 seed;               // the click's noise
};
// State shared by every voice: none.
struct Shared {};
}
