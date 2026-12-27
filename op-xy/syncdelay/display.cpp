#include "display.h"

// Clawd claps on the left each time a sound goes in, and a row of small Clawds, the
// echoes, answers: one a repeat, each dimmer than the one before, as many as
// Feedback lets you hear. They stand further apart the longer Time is, and each
// hops at the moment its repeat sounds. Spread parts the row: the left repeats
// step up and the right ones down. Nothing moves at rest.
namespace syncdelay {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

inline void display_reset(DisplayState& state) { state.started = 0; }

inline void display(DisplayState& state, const opxy::EffectScreenInput& input, Frame& frame) {
    PageHeader header{};
    opxy::ui::ParameterHeader<params::kTable>(header).draw(input, frame);

    const bool fresh = !state.started;
    if (fresh) {
        state = DisplayState();
        state.started = 1;
        state.hits.clear();
    }
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);
    const i32 time = input.normalized(params::Id::Time).toQ31();
    const i32 feedback = fxpage::knob(input.normalized(params::Id::Feedback).toQ31());
    const i32 spread = fxpage::knob(input.normalized(params::Id::Spread).toQ31());

    state.hits.pass(dt);
    if (fxpage::read(state.heard, input) && !still) {
        state.hits.hit();
        state.lean.to(unit);                    // toward the echoes
    }
    if (still) { state.hits.clear(); state.lean = clawd::Lean(); } else state.lean.step(dt);

    // The delay as the sound has it, or (before it has said) the knob's at 120.
    const u32 length = time < 0 ? 0 : static_cast<u32>(time) >> 28;
    static const i32 at_120[8] = {64, 96, 128, 192, 256, 384, 512, 1024};
    const i32 every = state.heard.known ? clamp(fxpage::seconds(state.heard.value), 16, 5 * unit) : at_120[length];
    const i32 apart = 30 + static_cast<i32>(length) * 6;        // px between echoes
    const u32 heard = 1 + static_cast<u32>(feedback * 5 >> 15); // repeats loud enough to show
    const i32 part = spread * s::side >> 15;
    for (u32 k = 0; k < s::echo_count; ++k) {
        const i32 x = s::row_x + static_cast<i32>(k) * apart;
        if (k >= heard || x > 456) { hide(frame, s::echo + k); continue; }
        i32 hop = 0;                                            // the highest of the hops its repeats give it
        for (u32 h = 0; h < 4; ++h) {
            const i32 one = clawd::hop(state.hits.age[h] - static_cast<i32>(k + 1) * every);
            if (one < hop || (hop == 0 && one > 0)) hop = one;
        }
        const i32 y = s::row_y + (k & 1 ? part : -part);
        place(frame, s::echo + k, x * unit, y * unit + hop / 2, unit, k, Paint::fill_and_stroke);
    }

    // Clawd hops and leans on each hit, with a spark at each hand; a blink goes with it.
    const i32 since = state.hits.latest();
    const clawd::Pose body = clawd::pose(s::feet_x, s::feet_y, state.lean, still ? -1 : since);
    const bool clap = !still && since < 102;
    for (u32 node = s::body; node < s::echo; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut && node < s::clap;
        if ((open_eye && clap) || (shut_eye && !clap) || (node >= s::clap && !clap)) { hide(frame, node); continue; }
        const i32 x = body.x + (open_eye || shut_eye ? state.lean.amount * 3 : 0);
        place(frame, node, x, body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
}
}
