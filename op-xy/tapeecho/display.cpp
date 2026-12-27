#include "display.h"

// Clawd, in headphones, stands at a reel-to-reel tape machine. Each sound that goes
// in is a mark on the tape at the record head; it rides to the play head in the
// time the echo takes, the play head lights as the repeat sounds, and the mark
// goes round again dimmer, as many times as Feedback lets you hear. Tone sets the
// tape's shade, dark to thin. The reels turn while the tape still sounds, and
// Clawd nods on each sound. Nothing moves at rest.
namespace tapeecho {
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
    const i32 tone = fxpage::knob(input.normalized(params::Id::Tone).toQ31());

    state.hits.pass(dt);
    if (fxpage::read(state.heard, input) && !still) {
        state.hits.hit();
        state.lean.to(unit);                    // toward the machine
    }
    if (still) { state.hits.clear(); state.lean = clawd::Lean(); } else state.lean.step(dt);
    const bool sounding = !still && state.heard.known && (state.heard.level & 65536u) != 0;

    // The echo's time as the tape has it, or (before the sound has said) the knob's at 120.
    const u32 length = time < 0 ? 0 : static_cast<u32>(time) >> 28;
    static const i32 at_120[8] = {64, 96, 128, 192, 256, 384, 512, 1024};
    const i32 every = state.heard.known ? clamp(fxpage::seconds(state.heard.value), 16, 5 * unit) : at_120[length];
    const u32 passes = 1 + static_cast<u32>(feedback * 5 >> 15);    // repeats loud enough to show

    // The reels turn in steps of 15 degrees, a turn every three seconds.
    if (sounding) state.angle = (state.angle + dt * 1200 / 1024) % 3600;
    for (u32 k = 0; k < 2; ++k) {
        place(frame, s::reel + k, s::reel_x[k] * unit, s::reel_y * unit, unit, 0, Paint::keep);
        turn(frame, s::reel + k, rotation(state.angle / 150 * 150));
    }
    place(frame, s::tape, 0, 0, unit, s::tape_shade + static_cast<u32>(tone * static_cast<i32>(s::tape_shades) >> 15), Paint::fill_and_stroke);

    // The marks: one a hit, on the pass it has reached, 3 px at a time.
    bool lit = false;
    for (u32 h = 0; h < s::mark_count; ++h) {
        const i32 age = state.hits.age[h];
        const u32 pass = static_cast<u32>(age / every);
        if (age >= fxpage::Hits::far || pass >= passes) { hide(frame, s::mark + h); continue; }
        const i32 along = age - static_cast<i32>(pass) * every;
        if (pass > 0 && along < 102) lit = true;                    // a repeat has just reached the play head
        const i32 x = s::rec_x + (s::play_x - s::rec_x) * along / every / 3 * 3;
        const u32 shade = s::mark_shade + (pass < s::mark_shades ? pass : s::mark_shades - 1);
        place(frame, s::mark + h, x * unit, (s::tape_y + 6) * unit, unit, shade, Paint::fill_and_stroke);
    }
    // The last pass arriving lights the head too.
    for (u32 h = 0; h < s::mark_count; ++h) {
        const i32 late = state.hits.age[h] - static_cast<i32>(passes) * every;
        if (state.hits.age[h] < fxpage::Hits::far && late >= 0 && late < 102) lit = true;
    }
    if (lit) place(frame, s::flash, 0, 0, unit, 0, Paint::keep); else hide(frame, s::flash);

    // Clawd nods on each hit; the headphones go along.
    const i32 since = state.hits.latest();
    const clawd::Pose body = clawd::pose(s::feet_x, s::feet_y, state.lean, still ? -1 : since);
    const bool blink = !still && since < 102;
    for (u32 node = s::body; node < s::reel; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut && node < s::phones;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        const i32 x = body.x + (open_eye || shut_eye ? state.lean.amount * 3 : 0);
        place(frame, node, x, body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
}
}
