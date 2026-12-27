#include "display.h"
#include "tables.h"

// Clawd, in shades and headphones, behind a table with a 909 on it. The kicks
// light the speakers' cones, and Clawd and the crowd jump; the snares flash the
// strobe; the hats throw two beams from under it, which sweep while an open hat
// rings; the toms light the 909's pads; the crash and the ride light a lamp each,
// which swings while it rings. A piece stays lit for as long as its sound rings
// (its key's decay). Snap sets how many sparks fly off a hit and tone how far.
// The row of marks is the 24 keys: the last one played is lit, and the one
// selected is underlined. The name of the last drum is top left. Nothing moves at
// rest.
namespace drums909 {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;      // Q10 seconds
const i32 flash = 123;        // sparks last 0.12 s

enum Shade : u32 { black = 0, idle = 1, lit = 2, hot = 3 };

inline void display_reset(DisplayState& state) { state.started = 0; }

static inline void restart(DisplayState& state) {
    state = DisplayState();
    state.started = 1;
    state.since_note = 30 * second;
    state.piece = s::piece_count;
    for (u32 i = 0; i < s::piece_count; ++i) state.struck[i] = 30 * second;
}

inline void display(DisplayState& state, const opxy::KitScreenInput& input, Frame& frame) {
    const bool fresh = !state.started;
    if (fresh) restart(state);
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);

    state.since_note = clamp(state.since_note + dt, 0, 30 * second);
    for (u32 i = 0; i < s::piece_count; ++i) {
        state.struck[i] = clamp(state.struck[i] + dt, 0, 30 * second);
        state.ringing[i] = state.ringing[i] > dt ? state.ringing[i] - dt : 0;
    }
    if (input.noteStarted() && !fresh) {
        // The pad just played, with its sound and controls. Where the host doesn't say (the SDK's
        // workbench), it is the selected key's.
        const bool told = input.triggerKey() >= 53 && input.triggerKey() < 53 + 24;
        const u32 played = told ? input.triggerModel() : input.model();
        const drumkit::Sound& sound = sounds[played < sound_count ? played : 0];
        const opxy::core::Span<const i32> controls = told ? input.triggerControls() : input.slots();
        const i32 decay = controls[1] < 0 ? 0 : controls[1] >> 16, tone = controls[2] < 0 ? 0 : controls[2] >> 16;
        const i32 snap = controls[3] < 0 ? 0 : controls[3] >> 16;
        state.piece = sound.piece;
        state.key = told ? input.triggerKey() - 53 : input.selectedKey() % 24;
        state.model = played < sound_count ? played : 0;
        state.since_note = 0;
        state.struck[sound.piece] = 0;
        // It rings about three of its time constants, a quarter to four times as long with the key's decay.
        const i32 ms = sound.decay_ms * 3 * drumkit::power(((decay - 16384) * 4096) >> 13) >> 12;
        state.ringing[sound.piece] = clamp(ms * 1049 >> 10, 82, 2 * second);
        state.open = sound.piece == s::piece_hat && (sound.choke & drumkit::opens);
        state.sparks = static_cast<u32>(snap * 5 >> 15);
        if (state.sparks > s::spark_count) state.sparks = s::spark_count;
        state.spread = 12 + (tone * 18 >> 15);
        if (sound.piece == s::piece_hat) state.beam = (state.beam + 1) % s::beam_count;
        if (!still) state.lean.to(sound.piece == s::piece_crash ? -unit : sound.piece == s::piece_ride ? unit
                                  : sound.piece == s::piece_hat ? (state.beam & 1 ? unit : -unit) : 0);
    }
    const bool hit = !still && state.piece < s::piece_count && state.since_note < flash;

    // The pieces: white as they are struck, light while they ring.
    u32 shade[s::piece_count];
    for (u32 piece = 0; piece < s::piece_count; ++piece)
        shade[piece] = state.ringing[piece] == 0 ? idle : state.struck[piece] < 72 ? hot : lit;
    const bool thump = !still && state.struck[s::piece_kick] < 72;                               // the cones jump
    for (u32 k = 0; k < 2; ++k)
        place(frame, s::cone + k, s::cone_x[k] * unit, s::cone_y * unit, thump ? unit + 96 : unit, shade[s::piece_kick], Paint::fill_and_stroke);
    place(frame, s::strobe, s::centre_x * unit, s::strobe_y * unit, unit, shade[s::piece_snare], Paint::fill_and_stroke);
    place(frame, s::pads, s::centre_x * unit, s::pads_y * unit, unit, shade[s::piece_tom], Paint::fill_and_stroke);
    for (u32 k = 0; k < 2; ++k) {
        const u32 piece = k ? s::piece_crash : s::piece_ride, node = k ? s::crash : s::ride;
        place(frame, node, (k ? s::crash_x : s::ride_x) * unit, s::lamp_y * unit, unit, shade[piece], Paint::fill_and_stroke);
        if (!still && state.ringing[piece]) turn(frame, node, rotation((state.struck[piece] / 154) & 1 ? 80 : -80));
    }
    // The beams: there while a hat rings, and an open hat sweeps them.
    for (u32 k = 0; k < 2; ++k) {
        if (!state.ringing[s::piece_hat]) { hide(frame, s::laser + k); continue; }
        const u32 sweep = state.open && !still ? static_cast<u32>(state.struck[s::piece_hat] / 154) : 0;
        const u32 way = (state.beam + sweep + (k ? 2 : 0)) % s::beam_count;
        place(frame, s::laser + k, s::emitter_x * unit, s::emitter_y * unit, 2 * unit, shade[s::piece_hat], Paint::fill_and_stroke);
        const Turn to = {s::beam_cos[way], k ? -s::beam_sin[way] : s::beam_sin[way]};
        turn(frame, s::laser + k, to);
    }

    // Clawd and the crowd jump on the kick; Clawd leans toward the lamp that lights and with the beams.
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const bool kicked = !still && state.piece == s::piece_kick;
    const clawd::Pose body = clawd::pose(s::centre_x, s::feet_y, state.lean, kicked ? state.since_note : -1);
    for (u32 node = s::phones; node <= s::shades; ++node) {
        place(frame, node, body.x + (node == s::shades ? state.lean.amount * 3 : 0), body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
    place(frame, s::crowd, s::centre_x * unit, s::crowd_y * unit + (kicked ? clawd::hop(state.since_note) : 0), unit, 0, Paint::keep);

    // Sparks fly off the hit for a moment.
    for (u32 k = 0; k < s::spark_count; ++k) {
        if (!hit || k >= state.sparks) { hide(frame, s::spark + k); continue; }
        static const i32 across[4] = {-2, 2, -1, 1}, up[4] = {1, 1, 2, 2};
        const i32 far = state.since_note < 61 ? state.spread / 2 : state.spread;
        place(frame, s::spark + k, (s::spark_x[state.piece] + across[k] * far / 2) * unit, (s::spark_y[state.piece] - up[k] * far / 2 - 6) * unit,
              unit, hot, Paint::fill_and_stroke);
    }

    // The keys: the last one played, and the one selected.
    if (state.piece < s::piece_count && state.ringing[state.piece])
        place(frame, s::mark, (s::keys_x + static_cast<i32>(state.key) * s::key_step) * unit, s::keys_y * unit, unit, hot, Paint::fill_and_stroke);
    else hide(frame, s::mark);
    const u32 selected = input.selectedKey() < 24 ? input.selectedKey() : 0;
    place(frame, s::select, (s::keys_x + static_cast<i32>(selected) * s::key_step) * unit, (s::keys_y + 5) * unit, unit, lit, Paint::fill_and_stroke);

    // The name: the last drum played while it rings, else the selected key's.
    const u32 named = state.piece < s::piece_count && state.since_note < 2 * second ? state.model : input.model();
    text(frame, 0, 8 * unit, 38 * unit, unit, named < sound_count ? sounds[named].name : "");
}
}
