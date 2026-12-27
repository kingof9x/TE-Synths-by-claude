#include "display.h"

// Clawd, in headphones, stands on a speaker lying on the floor. Each note makes
// Clawd jump (punch: how high; time: how long) and sends waves out across the
// floor: tone sets how many a note sends, decay how far they travel, drive how
// heavy and bright they are. Sub swells the cone, click throws sparks, and hold
// keeps the waves coming while a note is held. Nothing moves at rest.
//
// The picture is pixel art drawn with outlines (tools/make_panel.py). A wave is a
// ring that grows from the speaker, then two arcs that carry on outward; it moves
// in whole steps, so only a few nodes change in any frame.
namespace bass808 {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;       // Q10 seconds
const i32 wave_step = 6;       // waves move in steps of 6 px
const i32 wave_speed = 260;    // px a second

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
    state.since_note = state.since_wave = 30 * second;
    for (u32 i = 0; i < s::wave_count; ++i) state.waves[i].radius = -1;
}

static inline void send_wave(DisplayState& state, i32 reach) {
    Wave& wave = state.waves[state.next_wave++ % s::wave_count];
    wave.radius = s::ring_radius * unit;
    wave.reach = reach;
    state.since_wave = 0;
}

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
    opxy::ui::ParameterHeader<params::kTable>(state.header).draw(input, frame, s::header);

    const bool fresh = !state.started;
    if (fresh) restart(state);
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);
    const bool held = input.heldNotes() && input.heldNotes().value() > 0;
    const i32 punch = knob(input.normalized(params::Id::Punch).toQ31());
    const i32 time = knob(input.normalized(params::Id::Time).toQ31());
    const i32 decay = knob(input.normalized(params::Id::Decay).toQ31());
    const i32 drive = knob(input.normalized(params::Id::Drive).toQ31());
    const i32 tone = knob(input.normalized(params::Id::Tone).toQ31());
    const i32 click = knob(input.normalized(params::Id::Click).toQ31());
    const i32 sub = knob(input.normalized(params::Id::Sub).toQ31());
    const i32 hold = knob(input.normalized(params::Id::Hold).toQ31());

    // A wave travels further the longer the decay: 100 to 250 px from the speaker.
    const i32 reach = (100 + (decay * 150 >> 15)) * unit;
    const i32 gap = 154;                                         // 0.15 s between a note's waves

    state.since_note = clamp(state.since_note + dt, 0, 30 * second);
    state.since_wave = clamp(state.since_wave + dt, 0, 30 * second);
    if (input.noteStarted() && !fresh && !still) {
        state.since_note = 0;
        state.jump_height = (6 + (punch * 34 >> 15)) * unit;     // 6 to 40 px
        state.jump_time = 205 + (time * 512 >> 15);              // 0.2 to 0.7 s
        state.waves_due = 1 + static_cast<u32>(tone * 3 >> 15);  // 1 to 3 waves a note
        if (state.waves_due > 3) state.waves_due = 3;
        state.side ^= 1;
        state.lean.to(state.side ? unit : -unit);
        send_wave(state, reach);
        --state.waves_due;
    }
    if (!still) {
        if (state.waves_due && state.since_wave >= gap) {
            send_wave(state, reach);
            --state.waves_due;
        }
        // Hold keeps a held note sounding, so its waves keep coming: sooner the more hold.
        if (held && hold > 1638 && !state.waves_due && state.since_wave >= 1024 - (hold * 640 >> 15)) send_wave(state, reach);
    }

    // Waves: a ring out to twice its drawn size, then the two arcs.
    const u32 weight = 1 + static_cast<u32>(drive * 5 >> 15 > 4 ? 4 : drive * 5 >> 15);   // palette 1..5: dim to white
    for (u32 i = 0; i < s::wave_count; ++i) {
        Wave& wave = state.waves[i];
        const u32 ring = s::ring + i, left = s::arc + 2 * i, right = left + 1;
        if (still || wave.radius < 0) {
            hide(frame, ring); hide(frame, left); hide(frame, right);
            wave.radius = -1;
            continue;
        }
        const i32 radius = (wave.radius >> 10) / wave_step * wave_step;
        // It fades a shade in the last third of its way.
        const u32 shade = wave.radius * 3 > wave.reach * 2 && weight > 1 ? weight - 1 : weight;
        if (radius <= 2 * s::ring_radius) {
            place(frame, ring, s::centre_x * unit, s::floor_y * unit, radius * unit / s::ring_radius, shade, Paint::stroke);
            hide(frame, left); hide(frame, right);
        } else {
            hide(frame, ring);
            place(frame, left, (s::centre_x - radius) * unit, s::floor_y * unit, unit, shade, Paint::fill_and_stroke);
            place(frame, right, (s::centre_x + radius) * unit, s::floor_y * unit, unit, shade, Paint::fill_and_stroke);
        }
        wave.radius += wave_speed * dt;
        if (wave.radius > wave.reach) wave.radius = -1;
    }

    // The jump: up easing out, down easing in. Clawd leans a little each way in turn.
    const bool airborne = !still && state.jump_time > 0 && state.since_note < state.jump_time;
    i32 lift = 0;
    if (airborne) {
        const i32 u = state.since_note * 2048 / state.jump_time;             // 0..2048 across the jump
        const i32 rise = u < 1024 ? clawd::ease_out(u) : 1024 - clawd::ease_in(u - 1024);
        lift = (state.jump_height >> 10) * rise;                             // Q10 px
        lift = lift / 2048 * 2048;                                           // in steps of 2 px
    }
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const i32 x = s::centre_x * unit + state.lean.amount * 3, y = s::feet_y * unit - lift;
    const Turn tilt = rotation(state.lean.amount * 30 / 1024);
    for (u32 node = s::phones; node < s::spark; ++node) {
        // The eyes shut while Clawd is in the air.
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut;
        if ((open_eye && airborne) || (shut_eye && !airborne)) { hide(frame, node); continue; }
        place(frame, node, x, y, unit, 0, Paint::keep);
        turn(frame, node, tilt);
    }

    // The cone swells with sub, and kicks out on a note.
    const i32 kick = !still && state.since_note < 154 ? 154 - state.since_note : 0;   // 0.15 s
    const i32 swell = unit + (sub * 410 >> 15) + (kick * 2 / 64 * 64);
    place(frame, s::cone, s::centre_x * unit, s::floor_y * unit, clamp(swell, unit, 2 * unit), 0, Paint::keep);

    // The click: sparks either side for a moment, bigger with more click.
    for (u32 k = 0; k < 2; ++k) {
        if (still || click < 1638 || state.since_note >= 102) { hide(frame, s::spark + k); continue; }
        place(frame, s::spark + k, (s::centre_x + (k ? 84 : -84)) * unit, (s::floor_y - 22) * unit,
              unit / 2 + (click * 768 >> 15), 5, Paint::fill_and_stroke);
    }
}
}
