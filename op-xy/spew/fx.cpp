#include <opxy_generated/spew/parameters.hpp>
#include "core.h"

// Spew: a short feedback delay, the two sides feeding each other through a soft
// clip. On every step of the tempo its time jumps, with no fade, to a metallic ring
// of a few milliseconds or to a 32nd or 16th note stutter, drawn at random. Chaos
// moves the ring's pitch and how often the ring is drawn; the stutters stay exactly
// on the grid. Rate is how often it jumps. While the sequencer plays, the jumps
// fall on its steps; stopped, the effect counts steps itself at the project's tempo.
//
// On the OP-XY the send is the punch-in: the gate opens (18 ms) while sound comes
// in and closes (65 ms) when it stops, the feedback falls to 0.42 and what is in
// the lines rings out. A send effect: it returns only the wet sound, and Dry
// belongs to the stock mixer. The sound code is fxcore.h, the same on the OP-1 and
// the OP-1 Field.
namespace spew {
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
        fxc_spew_start(&state.spew, lines, lines + kLine, kLine);
        state.memory = buffer.words;
    }
    const params::Values controls{parameters};
    const unsigned tick = fxxy::tick_q8(transport.bpm_x10);
    const int chaos = fxxy::knob(controls.chaos().toQ31());
    const int feedback = fxxy::knob(controls.feedback().toQ31());
    const unsigned rate = static_cast<unsigned>(controls.rate());
    const unsigned ticks = fxc_rate_ticks[rate < static_cast<unsigned>(FXC_RATES) ? rate : static_cast<unsigned>(FXC_RATE_SIXTEENTH)];

    // Where the steps fall: on the sequencer's while it plays (one division a block, as
    // the SDK's own delay does for its tempo), and counted here while it is stopped.
    int step = FXC_STEP_FREE;
    if (transport.playing) {
        const opxy::u32 now = transport.ticks96 / ticks;
        step = !state.playing || now != state.step ? FXC_STEP_NOW : FXC_STEP_NONE;
        state.step = now;
    }
    state.playing = transport.playing;

    int a[opxy::block_frames], b[opxy::block_frames];
    fxxy::take(left, right, a, b);
    fxxy::hear(state.ear, a, b);
    if (state.ear.peak > 48) state.hold = 24;           // 35 ms
    else if (state.hold) --state.hold;
    fxc_spew_block(&state.spew, a, b, FXC_NULL, opxy::block_frames, tick, ticks, chaos, feedback, state.hold != 0, step);
    fxxy::give(a, b, left, right);
    fxxy::tell(audio, tick, state.spew.steps, state.spew.time, static_cast<opxy::u32>(state.spew.level));
    audio.publish_word(kWordLoud, static_cast<opxy::u32>(state.ear.level));     // how wide Clawd opens its mouth
}
}
