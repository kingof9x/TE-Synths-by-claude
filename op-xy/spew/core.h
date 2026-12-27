#pragma once
#include "fx_xy.h"

namespace spew {
// Two lines of 16-bit samples, 0.37 s a side, in the send's buffer (definition.json: bufferBytes 65536).
const opxy::u32 kLine = 16384;
const opxy::u32 kBufferWords = kLine;      // two 16-bit samples a word
const opxy::u32 kWordLoud = fxxy::word_total;   // the fifth word for the page (definition.json: audioWords 5)
struct State {
    fxc_spew spew;
    fxxy::Ear ear;
    const void* memory;     // the buffer the lines were started in
    opxy::u32 hold;         // blocks the gate stays open after the last sound
    opxy::u32 step;         // the sequencer's step the last jump was made on
    opxy::u32 playing;
};
void initialize(State& state);
void process(State& state, opxy::Buffer buffer, const opxy::Transport& transport, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters, const opxy::AudioContext& audio);
}
