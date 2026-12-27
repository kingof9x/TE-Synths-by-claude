#include "display.h"

// Clawd stands on a pillar of rock in a canyon at night and shouts HEY each time a
// sound goes in. The voice crosses to the left wall in the time the delay takes, and
// the rock lights up where it lands as the repeat sounds; then it crosses to the right
// wall, and so on, dimmer each time, as many times as Feedback lets you hear. Spread
// moves the walls apart. Nothing moves at rest.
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
    if (fxpage::read(state.heard, input) && !still) state.hits.hit();
    if (still) state.hits.clear();

    // The delay as the sound has it, or (before it has said) the knob's at 120.
    const u32 length = time < 0 ? 0 : static_cast<u32>(time) >> 28;
    static const i32 at_120[8] = {64, 96, 128, 192, 256, 384, 512, 1024};
    const i32 every = state.heard.known ? clamp(fxpage::seconds(state.heard.value), 16, 5 * unit) : at_120[length];
    const u32 heard = 1 + static_cast<u32>(feedback * 5 >> 15); // repeats loud enough to show

    // The walls stand where Spread puts them.
    const i32 gap = s::narrow + ((s::wide - s::narrow) * spread >> 15), reach = gap - 16;
    for (u32 node = s::curtain; node < s::rim; ++node) place(frame, node, (s::middle + (node & 1 ? gap : -gap)) * unit, 0, unit, 0, Paint::keep);

    // Each sound's voice: on its way to a wall, two arcs of it, the second one behind and dimmer.
    i32 landed[2] = {fxpage::Hits::far, fxpage::Hits::far};     // how long ago one last reached each wall, and how strong
    u32 strong[2] = {0, 0}, calls = 0;
    for (u32 h = 0; h < s::voice_count; ++h) {
        const i32 age = state.hits.age[h];
        const u32 trip = age >= fxpage::Hits::far ? heard + 1 : static_cast<u32>(age / every);
        const i32 since_wall = age - static_cast<i32>(trip) * every;
        const i32 way = trip & 1 ? 1 : -1;                      // the first crossing goes left
        for (u32 j = 0; j < 2; ++j) {
            const i32 on = since_wall * 1024 / every - static_cast<i32>(j) * 110;
            if (trip > heard - (heard > 1 ? 1 : 0) || on < 0) { hide(frame, s::arc + 2 * h + j); continue; }
            const i32 from = trip ? -way * reach : 0, to = way * reach;
            const u32 shade = trip + j < s::shade_count ? trip + j : s::shade_count - 1;
            place(frame, s::arc + 2 * h + j, (s::middle + from) * unit + (to - from) * on, s::voice_y * unit, 600 + on * 424 / 1024, shade, Paint::fill_and_stroke);
            turn(frame, s::arc + 2 * h + j, rotation(way > 0 ? 0 : 1800));
        }
        // What has reached a wall in the last 0.7 s.
        for (u32 back = 0; back < 3 && back < trip; ++back) {
            const u32 pass = trip - back;                       // 1: the first repeat
            const i32 ago = since_wall + static_cast<i32>(back) * every;
            if (pass > heard || ago >= 717 || age >= fxpage::Hits::far) continue;
            const u32 side = pass & 1 ? 0 : 1;
            if (ago < landed[side]) { landed[side] = ago; strong[side] = pass - 1; }
            if (ago < 512 && calls < s::call_count) {
                const u32 shade = ago < 82 ? 0 : pass < s::shade_count ? pass : s::shade_count - 1;
                const i32 scale = pass == 1 ? 1024 : pass == 2 ? 800 : 600;
                const i32 x = clamp(s::middle + (side ? gap : -gap), 30, 450);
                place(frame, s::call + calls++, x * unit, (104 - 14 * static_cast<i32>(pass > 2 ? 2 : pass - 1)) * unit - ago * 28, scale, shade, Paint::fill_and_stroke);
            }
        }
    }
    while (calls < s::call_count) hide(frame, s::call + calls++);

    // The rock lights up where it lands: a glow that spreads, and the wall's edge with it.
    for (u32 side = 0; side < 2; ++side) {
        const i32 ago = landed[side], x = (s::middle + (side ? gap : -gap)) * unit;
        const bool lit = ago < 512;
        const u32 pass = strong[side] < s::shade_count - 2 ? strong[side] : s::shade_count - 2;
        const u32 shade = !lit ? s::shade_rest : pass == 0 && ago < 205 ? s::shade_clawd : ago < 102 ? pass : pass + 1;
        place(frame, s::rim + side, x, 0, unit, shade, Paint::fill_and_stroke);
        const u32 fading = pass + 1 + static_cast<u32>(ago >> 7);
        if (lit && fading < s::shade_count) place(frame, s::glow + side, x, s::voice_y * unit, 500 + ago * 2, fading, Paint::fill_and_stroke);
        else hide(frame, s::glow + side);
    }
    if (!still && (landed[0] < 205 || landed[1] < 205)) state.lean.to(landed[0] < landed[1] ? -unit : unit);   // it looks where the echo came from
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);

    // Clawd shouts: up on its feet, eyes shut, mouth open, and the word over its head.
    const i32 since = state.hits.latest();
    const clawd::Pose body = clawd::pose(s::feet_x, s::feet_y, state.lean, still ? -1 : since);
    const bool shout = !still && since < 266;
    for (u32 node = s::body; node < s::shout; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut = node >= s::eye_shut;
        if ((open_eye && shout) || (shut && !shout)) { hide(frame, node); continue; }
        const i32 x = body.x + (open_eye || shut ? state.lean.amount * 3 : 0);
        place(frame, node, x, body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
    if (shout) place(frame, s::shout, s::middle * unit, 112 * unit - since * 40, unit + 200, 0, Paint::fill_and_stroke);
    else hide(frame, s::shout);
}
}
