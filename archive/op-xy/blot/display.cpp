#include "display.h"

// Clawd, in a beret, paints an ink blot on a folded page. The blot is four pairs of
// lobes mirrored about the fold. Cutoff sets its size; each note swells it by env
// mod and it shrinks back over decay. Resonance grows spikes above and below, wave
// turns the lobes from round to square a pair at a time, drive makes it drip, and
// accent throws droplets on each note. Clawd hops and leans in to dab at the page
// on each note (clawd_motion.h). Nothing moves at rest.
//
// The picture is pixel art drawn with outlines (tools/make_panel.py). The blot
// changes size in whole steps, so only a few nodes change in any frame.
namespace blot {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;      // Q10 seconds
const i32 size_step = 64;     // the blot changes size in steps of 1/16
const i32 fling = 358;        // droplets fly for 0.35 s

enum Shade : u32 { black = 0, grey = 1, light = 2, white = 3 };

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

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
    opxy::ui::ParameterHeader<params::kTable>(state.header).draw(input, frame, s::header);

    const bool fresh = !state.started;
    if (fresh) restart(state);
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);
    const i32 cutoff = knob(input.normalized(params::Id::Cutoff).toQ31());
    const i32 reso = knob(input.normalized(params::Id::Reso).toQ31());
    const i32 envmod = knob(input.normalized(params::Id::Envmod).toQ31());
    const i32 decay = knob(input.normalized(params::Id::Decay).toQ31());
    const i32 wave = knob(input.normalized(params::Id::Wave).toQ31());
    const i32 accent = knob(input.normalized(params::Id::Accent).toQ31());
    const i32 drive = knob(input.normalized(params::Id::Drive).toQ31());

    state.since_note = clamp(state.since_note + dt, 0, 30 * second);
    if (input.noteStarted() && !fresh && !still) {
        state.since_note = 0;
        state.swell = unit;
        state.flying = static_cast<u32>(accent * 9 >> 15);           // 0 to 8 droplets
        if (state.flying > s::droplet_count) state.flying = s::droplet_count;
        state.flash = accent > 16384;
        state.lean.to(unit);                                         // toward the page
    }
    // The envelope: it falls away over the decay, 0.04 to 0.64 s (and the same again to settle).
    const i32 tau = 41 + (decay * 614 >> 15);
    if (still) state.swell = 0;
    else if (state.swell) {
        i32 fall = state.swell * dt / tau;
        if (fall < 8) fall = 8;
        state.swell = state.swell > fall ? state.swell - fall : 0;
    }

    // The blot's size, Q10: 0.6 to 1.3 with cutoff, and up to 0.6 more while a note's envelope is open.
    // The spikes and the drips keep to the size cutoff gives, so a note's swell moves only the lobes.
    const i32 rest = clamp((614 + (cutoff * 717 >> 15)) / size_step * size_step, 512, 2 * unit);
    const i32 size = clamp(rest + ((envmod * 614 >> 15) * state.swell >> 10) / size_step * size_step, 512, 2 * unit);
    const u32 ink = state.swell > 512 && state.flash ? white : light;
    const u32 squares = static_cast<u32>((wave * (s::pair_count * 2 + 1) >> 15) + 1) / 2;   // pairs gone square, from the top
    const i32 top = s::middle_y * unit + s::pair_row[0] * rest - s::lobe_ry * clamp(rest * s::pair_share[0] / 100, 256, 2 * unit);
    const i32 bottom = s::middle_y * unit + s::pair_row[s::pair_count - 1] * rest
                     + s::lobe_ry * clamp(rest * s::pair_share[s::pair_count - 1] / 100, 256, 2 * unit);
    i32 widest = 0;
    for (u32 i = 0; i < s::pair_count; ++i) {
        const i32 scale = clamp(size * s::pair_share[i] / 100, 256, 2 * unit);
        const i32 reach = s::lobe_rx * scale * 4 / 5;                // the lobes overlap at the fold
        const i32 y = s::middle_y * unit + s::pair_row[i] * size;
        const bool square = i < squares;
        for (u32 side = 0; side < 2; ++side) {
            const u32 shown = (square ? s::square_lobe : s::round_lobe) + 2 * i + side;
            const u32 other = (square ? s::round_lobe : s::square_lobe) + 2 * i + side;
            place(frame, shown, s::fold_x * unit + (side ? reach : -reach), y, scale, ink, Paint::fill_and_stroke);
            hide(frame, other);
        }
        if (reach + s::lobe_rx * scale > widest) widest = reach + s::lobe_rx * scale;
    }

    // Resonance: three spikes above the blot and three below, taller the more of it.
    const i32 spike_scale = clamp((307 + (reso * 1741 >> 15)) / 64 * 64, 256, 2 * unit);
    for (u32 i = 0; i < s::spike_count; ++i) {
        const u32 node = s::spike + i;
        if (reso < 1310) { hide(frame, node); continue; }
        const bool under = i >= 3;
        const i32 across = (static_cast<i32>(i % 3) - 1) * 18 * rest;
        const i32 y = (under ? bottom - 4 * unit : top + 4 * unit) + (i % 3 == 1 ? 0 : under ? -3 * unit : 3 * unit);
        place(frame, node, s::fold_x * unit + across, y, i % 3 == 1 ? spike_scale : spike_scale * 3 / 4, light, Paint::fill_and_stroke);
        if (under) turn(frame, node, rotation(1800));
    }

    // Drive: drips under the blot, longer the more of it.
    const i32 drip_scale = clamp((drive * 2048 >> 15) / 64 * 64, 0, 2 * unit);
    for (u32 i = 0; i < s::drip_count; ++i) {
        const u32 node = s::drip + i;
        const i32 length = i == 1 ? drip_scale : drip_scale * (i ? 5 : 7) / 10;
        if (length < 192) { hide(frame, node); continue; }
        const i32 across = (static_cast<i32>(i) * 26 - 30) * rest;
        place(frame, node, s::fold_x * unit + across, bottom - (i == 1 ? 2 : 8) * unit, length, light, Paint::fill_and_stroke);
    }

    // Accent: droplets fly out from the blot on each note, in steps.
    for (u32 i = 0; i < s::droplet_count; ++i) {
        const u32 node = s::droplet + i;
        if (still || i >= state.flying || state.since_note >= fling) { hide(frame, node); continue; }
        const i32 out = widest / unit + clawd::ease_out(state.since_note * 1024 / fling) * 70 / 1024;
        const i32 distance = out / 12 * 12;
        i32 x = s::fold_x + distance * s::droplet_cos[i] / 1024, y = s::middle_y + distance * s::droplet_sin[i] * 3 / 4 / 1024;
        x = clamp(x, 0, 480); y = clamp(y, 44, 214);
        place(frame, node, x * unit, y * unit, state.since_note * 2 < fling ? unit : unit / 2, white, Paint::fill_and_stroke);
    }

    // Clawd hops on each note and leans in toward the page; the beret and the brush go along.
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const clawd::Pose body = clawd::pose(s::feet_x, s::feet_y, state.lean, still ? -1 : state.since_note);
    const bool blink = !still && state.since_note < 102;
    for (u32 node = s::body; node < s::node_count; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut && node < s::beret;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        // The eyes look where Clawd leans: 3 px further across.
        const i32 x = body.x + (open_eye || shut_eye ? state.lean.amount * 3 : 0);
        place(frame, node, x, body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
}
}
