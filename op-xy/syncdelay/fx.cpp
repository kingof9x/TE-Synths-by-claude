#include <opxy_generated/syncdelay/parameters.hpp>
#include "core.h"

// Sync delay: clean repeats on the stock note lengths at the project's tempo. The
// two sides' mean goes in on the left and each repeat crosses over, so a sound
// comes back left, right, left, each time softer by Feedback. Spread at 0 puts
// every repeat in the middle. A new time is cross-faded in: no click and no pitch
// slide. A send effect: it returns only the repeats, and Dry belongs to the stock
// mixer. The sound code is fxcore.h, the same on the OP-1 and the OP-1 Field.
namespace syncdelay {
void initialize(State& state) {
    // An engine reset runs this again: process starts the lines afresh.
    state = State();
}

void process(State& state, opxy::Buffer buffer, const opxy::Transport& transport, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters, const opxy::AudioContext& audio) {
    if (!buffer.words || buffer.count < kBufferWords) {
        fxxy::silence(left, right);
        return;
    }
    if (state.memory != buffer.words) {
        short* const lines = reinterpret_cast<short*>(buffer.words);
        fxc_delay_start(&state.delay, lines, lines + kLine, kLine);
        state.memory = buffer.words;
    }
    const auto word = [parameters](params::Id id) { return parameters[static_cast<unsigned>(id)]; };
    const unsigned tick = fxxy::tick_q8(transport.bpm_x10);
    const unsigned time = fxc_frames(tick, fxxy::length_ticks(word(params::Id::Time)), kLine);
    const int feedback = fxc_mul(fxxy::knob(word(params::Id::Feedback)), 31130);      // to 0.95
    const int spread = fxxy::knob(word(params::Id::Spread)) + 1;
    int a[opxy::block_frames], b[opxy::block_frames];
    fxxy::take(left, right, a, b);
    fxxy::hear(state.ear, a, b);
    fxc_delay_block(&state.delay, a, b, opxy::block_frames, time, feedback, spread, 1);
    fxxy::give(a, b, left, right);
    fxxy::tell(audio, tick, state.ear.hits, time, static_cast<opxy::u32>(state.ear.level));
}
}
