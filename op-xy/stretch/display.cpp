#include "display.h"

// The sample's own waveform runs across the top: 96 steps, each drawn from the
// lowest to the highest value the sample reaches in that step, so no peak is
// missed. That is as fine as the OP-XY tells a screen about a sample. A marker
// stands at each end of the loop, and Clawd stands on the floor between them,
// holding them apart with a rope: the dashes spread as the loop grows. A note
// makes Clawd hop, and lean the way the loop plays. Nothing moves at rest.
//
// The screen can't see where in the loop a voice is playing, so it draws no play
// line rather than a guessed one.
namespace stretch {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;       // Q10 seconds

// A Q31 control as Q15, 0..32767.
static inline i32 knob(i32 value) { return value < 0 ? 0 : value >> 16; }

inline void display_reset(DisplayState& state) {
    state.header.reset();
    state.started = 0;
}

static inline void restart(DisplayState& state) {
    const PageHeader header = state.header;
    state = DisplayState();
    state.header = header;
    state.started = 1;
    state.since_note = 30 * second;
}

inline void display(DisplayState& state, const opxy::SampleScreenInput& input, Frame& frame) {
    opxy::ui::ParameterHeader<params::kTable>(state.header).draw(input, frame, s::header);

    const bool fresh = !state.started;
    if (fresh) restart(state);
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);
    const SampleOverview& sample = input.sampleOverview();
    const bool loaded = sample.assigned && sample.loaded && sample.frames > 0;

    // The waveform: reshaped only when the sample changes.
    const u32 wanted = loaded ? (sample.generation ? sample.generation : 1) : 0;
    const bool redraw = fresh || wanted != state.drawn;
    if (redraw) {
        state.drawn = wanted;
        state.key = state.key + 1 ? state.key + 1 : 1;
    }
    for (u32 k = 0; k < s::path_count; ++k) {
        Frame::path_type& path = frame.paths[s::wave + k];
        for (u32 j = 0; j < s::edge; ++j) {
            const u32 bin = k * (s::edge - 1) + j < overview_bins ? k * (s::edge - 1) + j : overview_bins - 1;
            // 16 bits to the half height, Q10 px: up is negative. Never thinner than a pixel.
            i32 top = loaded ? -(sample.high[bin] * s::wave_half >> 5) : 0, bottom = loaded ? -(sample.low[bin] * s::wave_half >> 5) : 0;
            if (bottom - top < unit) { const i32 middle = (top + bottom) / 2; top = middle - unit / 2; bottom = middle + unit / 2; }
            const i32 x = -s::path_width / 2 + s::bin_width / 2 + static_cast<i32>(j) * s::bin_width;
            path.points[j].x = x;
            path.points[j].y = top;
            path.points[2 * s::edge - 1 - j].x = x;
            path.points[2 * s::edge - 1 - j].y = bottom;
        }
        path.key = state.key;
        place(frame, s::wave + k, s::wave_x * unit + s::path_width / 2 + static_cast<i32>(k) * s::path_width, s::wave_mid * unit, unit, 0, Paint::keep);
    }

    // The loop on the screen: the start and end controls within the sample's own outer markers.
    i32 xa = s::wave_x, xb = s::wave_x + s::wave_width;
    if (loaded) {
        const u32 begin = sample.begin < sample.frames ? sample.begin : sample.frames;
        const u32 end = sample.end > begin && sample.end <= sample.frames ? sample.end : sample.frames;
        const u32 length = end - begin;
        u32 from = (length >> 5) * static_cast<u32>(knob(input.normalized(params::Id::Start).toQ31())) >> 10;
        u32 to = (length >> 5) * static_cast<u32>(knob(input.normalized(params::Id::End).toQ31()) + 1) >> 10;
        if (to < from) { const u32 t = from; from = to; to = t; }
        // Frames to px without a 64-bit product: the sample is under 2^21 frames.
        const u32 per = sample.frames >> 9 ? sample.frames >> 9 : 1;
        xa = s::wave_x + static_cast<i32>(((begin + from) >> 9) * static_cast<u32>(s::wave_width) / per);
        xb = s::wave_x + static_cast<i32>(((begin + to) >> 9) * static_cast<u32>(s::wave_width) / per);
        xa = clamp(xa, s::wave_x, s::wave_x + s::wave_width);
        xb = clamp(xb, xa, s::wave_x + s::wave_width);
    }
    if (loaded) {
        place(frame, s::mark, xa * unit, s::mark_y * unit, unit, 0, Paint::keep);
        place(frame, s::mark + 1, xb * unit, s::mark_y * unit, unit, 0, Paint::keep);
    } else {
        hide(frame, s::mark);
        hide(frame, s::mark + 1);
    }

    // Clawd, in the middle of the loop: a note is a hop, and a lean the way the loop plays.
    state.since_note = clamp(state.since_note + dt, 0, 30 * second);
    const bool backwards = (input.normalized(params::Id::Reverse).toQ31() > 0x40000000) != (loaded && sample.reverse);
    if (input.noteStarted() && !fresh && loaded) {
        state.since_note = 0;
        if (!still) state.lean.to(backwards ? -unit : unit);
    }
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const i32 centre = clamp((xa + xb) / 2, s::wave_x + s::reach, s::wave_x + s::wave_width - s::reach);
    const clawd::Pose body = clawd::pose(centre, s::floor_y, state.lean, still ? -1 : state.since_note);
    const bool blink = !still && state.since_note < 154;
    for (u32 node = s::body; node < s::node_count; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        place(frame, node, body.x + (node > s::body ? state.lean.amount * 3 : 0), body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }

    // The rope: dashes spread evenly from each hand to its marker.
    for (u32 side = 0; side < 2; ++side) {
        const i32 hand = centre + (side ? s::reach : -s::reach), far = side ? xb : xa;
        const i32 span = side ? far - hand : hand - far;
        for (u32 k = 0; k < s::dashes; ++k) {
            const u32 node = s::rope + side * s::dashes + k;
            if (!loaded || span < 12) { hide(frame, node); continue; }
            const i32 along = span * static_cast<i32>(2 * k + 1) / static_cast<i32>(2 * s::dashes);
            place(frame, node, (side ? hand + along : hand - along) * unit, s::rope_y * unit, unit, 0, Paint::keep);
        }
    }

    text(frame, s::message, s::wave_x * unit, 140 * unit, unit, !sample.assigned ? "no sample loaded" : !loaded ? "loading" : "");
}
}
