#pragma once
#include <opxy/hardware/AudioFormat.hpp>

namespace blot {
// One note. The filter's states carry on from note to note, as blot's do.
struct Voice {
    opxy::u32 phase;      // the oscillator, 2^32 a cycle
    opxy::i32 y[4];       // the ladder's stages, Q20
    opxy::i32 env;        // the filter envelope, Q24
    opxy::i32 hp;         // the feedback high-pass, Q20
};
// State shared by every voice: none.
struct Shared {};
}
