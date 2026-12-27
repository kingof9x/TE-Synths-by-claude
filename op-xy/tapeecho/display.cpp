#include "display.h"

// Clawd keeps a loop of tape going: out of the machine at the bottom, along the floor, up
// over Clawd and back in at the top, in as many loops as Feedback lets you hear repeats of.
// While the tape sounds, each loop grows and shrinks and goes from round to wide to tall
// by itself, and a sound that comes through blows it open. A sound rides the tape all the
// way round in the time the echo takes and lights the upper head as it is heard, then goes
// round again, dimmer each time. Tone sets the tape's shade: dark, open or thin. Nothing
// moves at rest.
namespace tapeecho {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

inline void display_reset(DisplayState& state) { state.started = 0; }

// A sine by a parabola, Q10, of an angle in 1024ths of a turn: for swaying, not for drawing.
static inline i32 swing(i32 angle) {
    const i32 half = angle & 511, arch = half * (512 - half) >> 6;
    return angle & 512 ? -arch : arch;
}

struct Place { i32 x, y; };                 // Q10 px

// The slack line from Clawd's hand (q 0) to the upper head (q 1024).
struct Line {
    Place hand;
    i32 slack, ripple;                      // px, and the ripple's angle
    Place at(i32 q) const {
        const i32 bow = swing(q >> 1);
        return {hand.x + (s::slot_x + 5 - s::hand_x) * q, hand.y + ((s::in_y * unit - hand.y) >> 5) * q / 32 + slack * bow + swing(q * 2 - ripple) * 3 / 2 * (bow >> 4) / 64};
    }
};
// A loop laid in it: the place on the line it stands on, its half width and half height, and how far its top leans.
struct Ring {
    Place foot;
    i32 q, wide, tall, lean;                // q along the line, Q10 px, Q10 px, Q10
    Place at(u32 k) const {
        const i32 rise = s::round_at[k][1] * (tall >> 4) >> 6;
        return {foot.x - (s::round_at[k][0] * (wide >> 4) >> 6) + ((rise >> 4) * lean >> 6), foot.y - rise};
    }
};
// The arc over Clawd, from the floor to the hand.
struct Arc {
    Place to[4];
    Place at(i32 q) const {                 // q 0 .. 64
        const i32 u = 64 - q, a = u * u * u >> 6, b = 3 * u * u * q >> 6, c = 3 * u * q * q >> 6, d = q * q * q >> 6;        // together 4096
        return {(a * (to[0].x >> 6) + b * (to[1].x >> 6) + c * (to[2].x >> 6) + d * (to[3].x >> 6)) >> 6,
                (a * (to[0].y >> 6) + b * (to[1].y >> 6) + c * (to[2].y >> 6) + d * (to[3].y >> 6)) >> 6};
    }
};
static inline Place mix(const Place& a, const Place& b, i32 part) {     // part 0 .. 256
    return {a.x + (b.x - a.x) / 256 * part, a.y + (b.y - a.y) / 256 * part};
}

// A strip of tape drawn as a hair-thin outline, out and back, about a middle (px): the line round it gives it its width.
template <class Way> static inline void strip(DisplayState& state, Frame& frame, u32 node, i32 mx, i32 my, const Way& way) {
    auto& path = frame.paths[node];
    const u32 half = s::points / 2;
    for (u32 k = 0; k < half; ++k) {
        const Place p = way(static_cast<i32>(k));
        const i32 x = clamp(p.x - mx * unit, -63 * unit, 63 * unit), y = clamp(p.y - my * unit, -63 * unit, 63 * unit);
        path.points[k].x = x - 300;
        path.points[k].y = y - 500;
        path.points[s::points - 1 - k].x = x + 300;
        path.points[s::points - 1 - k].y = y + 500;
    }
    path.key = ++state.key ? state.key : ++state.key;
}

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
    if (fxpage::read(state.heard, input) && !still) state.hits.hit();
    if (still) state.hits.clear();
    const bool sounding = !still && state.heard.known && (state.heard.level & 65536u) != 0;

    // The echo's time as the tape has it, or (before the sound has said) the knob's at 120.
    const u32 length = time < 0 ? 0 : static_cast<u32>(time) >> 28;
    static const i32 at_120[8] = {64, 96, 128, 192, 256, 384, 512, 1024};
    const i32 every = state.heard.known ? clamp(fxpage::seconds(state.heard.value), 16, 5 * unit) : at_120[length];
    const u32 loops = 1 + static_cast<u32>((feedback * 3 + 16384) >> 15);
    const u32 shade = tone < 13107 ? 0 : tone > 19660 ? 2 : 1;

    // Everything sways by one clock that runs while the tape sounds: 1024 a second.
    if (sounding) state.angle = (state.angle + dt) & 0xffffff;
    const i32 t = state.angle, since = state.hits.latest();
    const i32 kick = still || since >= 384 ? 0 : (384 - since) * (384 - since) / 144;        // 1024 as a sound goes in

    // The spools: the more feedback, the more has come off the first. They turn in steps of 15 degrees.
    for (u32 k = 0; k < 2; ++k) {
        const i32 x = (s::spool_x[k]) * unit, wound = k ? 560 + feedback * 400 / 32768 : 1000 - feedback * 400 / 32768;
        place(frame, s::spool + k, x, s::spool_y * unit, wound, s::wound_shade + shade, Paint::fill_and_stroke);
        place(frame, s::spoke + k, x, s::spool_y * unit, unit, 0, Paint::keep);
        turn(frame, s::spoke + k, rotation(t / 48 % 24 * 150));
    }
    place(frame, s::haze, s::feet_x * unit, s::haze_y * unit, unit + kick / 128 * 24, 0, Paint::keep);
    if (still || since >= 820) hide(frame, s::ring); else place(frame, s::ring, s::feet_x * unit, s::haze_y * unit, unit / 3 + since * 13 / 10, 0, Paint::keep);

    // Clawd rocks on its feet and is thrown up by each sound; the headphones go along.
    if (sounding) state.lean.to(swing(t * 3 / 8 + 200));
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    clawd::Pose body = clawd::pose(s::feet_x, 0, state.lean, -1);
    const i32 thrown = still || since >= 430 ? 0 : since * (430 - since) * 12 / 45;           // up to 12 px, and down
    body.y = s::feet_y * unit - thrown;
    const bool blink = !still && since < 266;
    for (u32 node = s::body; node <= s::phones; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut && node < s::phones;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        place(frame, node, body.x + (open_eye || shut_eye ? state.lean.amount * 3 : 0), body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }

    // The tape: the arc over Clawd stretches, the line sags and pulls up, and the loops breathe, each at its own pace.
    const i32 arch = 22 * unit + swing(t * 25 / 128) * 12 + kick * 12, side = 10 * unit + swing(t / 4 + 163) * 9;
    const Line line = {{s::hand_x * unit, s::hand_y * unit - thrown + swing(t) * 2}, 12 + 9 * swing(t * 9 / 64) / unit, t};
    const Arc arc = {{{s::floor_end * unit, s::floor_y * unit}, {(s::floor_end + 74) * unit + side * 2, (s::floor_y - 14) * unit - arch},
                      {(s::hand_x - 8) * unit - side, 112 * unit - thrown - arch}, line.hand}};
    const i32 share = 65536 * 4 / (static_cast<i32>(loops) * 256 + 141);                       // a loop's part of the line, Q10
    Ring ring[s::loop_count];
    for (u32 l = 0; l < loops; ++l) {
        const i32 k = static_cast<i32>(l), q = (k * 256 + 199) * share >> 8;
        i32 open = 0;                                                   // a sound that comes through
        for (u32 h = 0; h < s::mark_count; ++h) {
            const i32 age = state.hits.age[h];
            if (age >= 6 * every) continue;
            const i32 off = (age % every) * 1024 / every - 594 - q * 430 / 1024, near = 110 - (off < 0 ? -off : off);
            const i32 much = near * 9 >> (age / every < 3 ? age / every : 3);
            if (near > 0 && much > open) open = much;
        }
        const i32 big = 760 + swing(t * 11 / 32 - k * 342) * 5 / 16 + open * 5 / 8 + kick / 5;       // Q10
        const i32 shape = swing(t * 15 / 64 + k * 391);
        ring[l].q = q;
        ring[l].foot = line.at(q);
        ring[l].wide = clamp(17 * big * ((2048 + shape) >> 4) / 128, 8 * unit, 124 * share * 5 / 8);
        ring[l].tall = clamp(19 * big * ((2276 - shape) >> 4) / 128, 8 * unit, clamp((ring[l].foot.y - s::top * unit) / 2, 8 * unit, 31 * unit));
        ring[l].lean = swing(t * 23 / 128 + k * 277) * 5 / 16;
    }
    if (fresh || sounding || kick || thrown || loops != state.loops) {
        strip(state, frame, s::line, s::line_x, s::line_y, [&](i32 k) { return line.at(k * 1024 / 15); });
        strip(state, frame, s::arc, s::arc_x, s::arc_y, [&](i32 k) { return arc.at(k * 64 / 15); });
        for (u32 l = 0; l < (fresh ? s::loop_count : loops); ++l) {         // the first frame needs a shape for every one
            const Ring& one = ring[l < loops ? l : 0];
            auto& path = frame.paths[s::loop + l];
            for (u32 k = 0; k < s::points; ++k) {
                const Place p = one.at(k);
                path.points[k].x = p.x - one.foot.x;
                path.points[k].y = p.y - one.foot.y;
            }
            path.key = ++state.key ? state.key : ++state.key;
            place(frame, s::loop + l, one.foot.x, one.foot.y, unit, shade, Paint::stroke);
        }
        state.loops = loops;
    }
    place(frame, s::line, s::line_x * unit, s::line_y * unit, unit, shade, Paint::stroke);
    place(frame, s::arc, s::arc_x * unit, s::arc_y * unit, unit, shade, Paint::stroke);
    place(frame, s::floor, s::slot_x * unit, s::floor_y * unit, unit, shade, Paint::stroke);
    for (u32 l = 0; l < s::loop_count; ++l) if (l < loops) opxy::draw::shade(frame, s::loop + l, shade, Paint::stroke); else hide(frame, s::loop + l);

    // Each sound on its way: along the floor, over Clawd, then down the line and once round each loop.
    bool heard = false;
    for (u32 n = 0; n < 2 * s::mark_count; ++n) {
        const i32 age = state.hits.age[n >> 1] - (n & 1 ? every / 24 : 0);
        const u32 pass = age < 0 ? 0 : static_cast<u32>(age / every);
        if (age < 0 || age >= fxpage::Hits::far || pass > loops) { hide(frame, s::mark + n); continue; }
        const i32 into = age - static_cast<i32>(pass) * every, along = into * 1024 / every;
        if (pass && !(n & 1) && into < 142) heard = true;
        Place p;
        if (along < 368) {
            const i32 step = along * s::floor_steps * 256 / 368, k = step >> 8;
            const Place a = {s::floor_at[k][0] * unit, s::floor_at[k][1] * unit}, b = {s::floor_at[k + 1][0] * unit, s::floor_at[k + 1][1] * unit};
            p = mix(a, b, step & 255);
        } else if (along < 594) {
            p = arc.at((along - 368) * 64 / 226);
        } else {
            // the line is as long as two loops: each stretch of it, then the loop at its end
            const i32 whole = 1024 + static_cast<i32>(loops) * 512;
            i32 left = (along - 594) * whole / 430, from = 0;
            p = line.at(1024);
            for (u32 l = 0; l <= loops; ++l) {
                const i32 to = l < loops ? ring[l].q : 1024;
                if (left < to - from) { p = line.at(from + left); break; }
                left -= to - from;
                from = to;
                if (l == loops) break;
                if (left < 512) {
                    const u32 k = static_cast<u32>(left) >> 4;
                    p = mix(ring[l].at(k), ring[l].at((k + 1) % s::points), (left & 15) * 16);
                    break;
                }
                left -= 512;
            }
        }
        const u32 dim = pass < s::mark_shades ? pass : s::mark_shades - 1;
        place(frame, s::mark + n, p.x, p.y, unit - static_cast<i32>(dim) * 90, s::mark_shade + dim, Paint::fill_and_stroke);
    }
    const bool in = !still && since < 142;
    for (u32 k = 0; k < 3; ++k) if (k < 2 ? in : heard) place(frame, s::flash + k, 0, 0, unit, 0, Paint::keep); else hide(frame, s::flash + k);
}
}
