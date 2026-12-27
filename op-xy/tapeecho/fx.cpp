#include <opxy_generated/tapeecho/parameters.hpp>
#include "core.h"

// Tape echo: one line in the middle, on the stock note lengths at the project's
// tempo. Tone darkens the repeats below half and thins them above it, a soft clip
// sits in the loop so high Feedback saturates instead of running away, the pitch
// wanders a little as tape does, and a new time is slid to, so the pitch bends
// while it changes. A send effect: it returns only the repeats, and Dry belongs to
// the stock mixer. The sound code is fxcore.h, the same on the OP-1 and the OP-1 Field.
namespace tapeecho {
void initialize(State& state) {
    // An engine reset runs this again: process starts the line afresh.
    state = State();
}

void process(State& state, opxy::Buffer buffer, const opxy::Transport& transport, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters, const opxy::AudioContext& audio) {
    if (!buffer.words || buffer.count < kBufferWords) {
        fxxy::silence(left, right);
        return;
    }
    if (state.memory != buffer.words) {
        fxc_echo_start(&state.echo, reinterpret_cast<short*>(buffer.words), kLine);
        state.memory = buffer.words;
    }
    const auto word = [parameters](params::Id id) { return parameters[static_cast<unsigned>(id)]; };
    const unsigned tick = fxxy::tick_q8(transport.bpm_x10);
    const unsigned time = fxc_frames(tick, fxxy::length_ticks(word(params::Id::Time)), kLine - FXC_ECHO_MARGIN);
    const int feedback = fxc_mul(fxxy::knob(word(params::Id::Feedback)), 32112);      // to 0.98
    const int tone = fxxy::knob(word(params::Id::Tone));
    int a[opxy::block_frames], b[opxy::block_frames];
    fxxy::take(left, right, a, b);
    fxxy::hear(state.ear, a, b);
    fxc_echo_block(&state.echo, a, b, opxy::block_frames, time, feedback, tone, 1);
    fxxy::give(a, b, left, right);
    // The page gets the time as the tape has it now (it slides), and whether the tape still sounds.
    const opxy::u32 sounding = fxc_echo_silent(&state.echo) ? 0u : 65536u;
    fxxy::tell(audio, tick, state.ear.hits, static_cast<opxy::u32>(state.echo.time) >> 8,
               static_cast<opxy::u32>(state.ear.level) | sounding);
}
}
