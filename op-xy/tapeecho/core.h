#pragma once
#include "fx_xy.h"

namespace tapeecho {
// One line of 16-bit samples, 2.97 s, in the send's buffer (definition.json: bufferBytes 262144).
const opxy::u32 kLine = 131072;
const opxy::u32 kBufferWords = kLine / 2;  // two 16-bit samples a word
struct State {
    fxc_echo echo;
    fxxy::Ear ear;
    const void* memory;     // the buffer the line was started in
};
void initialize(State& state);
void process(State& state, opxy::Buffer buffer, const opxy::Transport& transport, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters, const opxy::AudioContext& audio);
}
