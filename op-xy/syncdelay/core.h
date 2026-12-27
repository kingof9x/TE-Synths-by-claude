#pragma once
#include "fx_xy.h"

namespace syncdelay {
// Two lines of 16-bit samples, 2.97 s a side, in the send's buffer (definition.json: bufferBytes 524288).
const opxy::u32 kLine = 131072;
const opxy::u32 kBufferWords = kLine;      // two 16-bit samples a word
struct State {
    fxc_delay delay;
    fxxy::Ear ear;
    const void* memory;     // the buffer the lines were started in
};
void initialize(State& state);
void process(State& state, opxy::Buffer buffer, const opxy::Transport& transport, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters, const opxy::AudioContext& audio);
}
