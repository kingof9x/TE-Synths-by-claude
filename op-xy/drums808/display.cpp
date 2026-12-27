#include "display.h"
#include "tables.h"

// Clawd behind the whole kit, a stick in each hand and a piece for every drum. The
// piece a key plays lights up, Clawd dashes to it and a stick comes down on that
// one; the kick makes Clawd hop, and for a clap the sticks knock together. A piece stays lit for as
// long as its sound rings (its key's decay), an open hat lifts its top plate, and
// the cymbal swings. Snap sets how many sparks fly off a hit and tone how far.
// The row of marks is the 24 keys: the last one played is lit, and the one
// selected is underlined. The name of the last drum is top left. Nothing moves at
// rest.
namespace drums808 {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;      // Q10 seconds
const i32 swing = 123;        // a stick stays down 0.12 s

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
        if (!still) state.go = s::strike_go[sound.piece] * unit;
        if (!still) state.lean.to(s::strike_hand[sound.piece] == 0 ? -unit : s::strike_hand[sound.piece] == 1 ? unit : 0);
    }
    // Clawd stays where it struck for half a second, then strolls back to the middle.
    if (still) state.go = 0;
    else if (state.since_note > second / 2) {
        const i32 by = dt * 256;
        state.go = state.go > by ? state.go - by : state.go < -by ? state.go + by : 0;
    }
    const bool hit = !still && state.piece < s::piece_count && state.since_note < swing;

    // The pieces: white as they are struck, light while they ring.
    for (u32 piece = 0; piece < s::piece_count; ++piece) {
        const u32 shade = state.ringing[piece] == 0 ? idle : state.struck[piece] < 72 ? hot : lit;
        const u32 node = s::piece_node[piece];
        if (node >= s::node_count) continue;                             // the clap: Clawd's own sticks
        i32 x = s::piece_x[piece] * unit, y = s::piece_y[piece] * unit, scale = unit;
        if (piece == s::piece_kick && !still && state.struck[piece] < 72) scale = unit + 64;     // the kick's skin jumps
        place(frame, node, x, y, scale, shade, Paint::fill_and_stroke);
        if (piece == s::piece_cymbal && !still && state.ringing[piece])                         // the cymbal swings while it rings
            turn(frame, node, rotation((state.struck[piece] / 154) & 1 ? 60 : -60));
        if (piece == s::piece_hat) {
            const bool lifted = state.open && state.ringing[piece];
            place(frame, s::hat_top, x, y - (lifted ? 5 : 0) * unit, unit, shade, Paint::fill_and_stroke);
        }
    }

    // Clawd hops on the kick and leans toward the side a stick comes down on.
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const bool kicked = !still && state.piece == s::piece_kick;
    clawd::Pose body = clawd::pose(s::centre_x, s::feet_y, state.lean, kicked ? state.since_note : -1);
    body.x += state.go;
    const bool clap = hit && state.piece == s::piece_clap;
    const bool blink = clap || (hit && state.piece == s::piece_kick);
    for (u32 node = s::body; node < s::spark; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        place(frame, node, body.x + (node > s::body ? state.lean.amount * 3 : 0), body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }

    // The sticks: at rest they point up and out; the striking hand's comes down on the piece.
    for (u32 hand = 0; hand < 2; ++hand) {
        const i32 x = body.x + (hand ? s::hand_dx : -s::hand_dx) * unit, y = body.y + (s::hand_y - s::feet_y) * unit;
        const bool down = hit && s::strike_hand[state.piece] == hand;
        place(frame, s::stick + hand, x, y, down ? s::strike_scale[state.piece] : clap ? s::clap_scale : unit, hot, Paint::fill_and_stroke);
        const Turn rest = {s::rest_cos[hand], s::rest_sin[hand]}, strike = {s::strike_cos[state.piece < s::piece_count ? state.piece : 0], s::strike_sin[state.piece < s::piece_count ? state.piece : 0]};
        const Turn knock = {s::clap_cos[hand], s::clap_sin[hand]};
        turn(frame, s::stick + hand, down ? strike : clap ? knock : rest);
    }

    // Sparks fly off the hit for a moment.
    for (u32 k = 0; k < s::spark_count; ++k) {
        if (!hit || k >= state.sparks) { hide(frame, s::spark + k); continue; }
        static const i32 across[4] = {-2, 2, -1, 1}, up[4] = {1, 1, 2, 2};
        const i32 far = state.since_note < 61 ? state.spread / 2 : state.spread;
        place(frame, s::spark + k, (s::strike_x[state.piece] + across[k] * far / 2) * unit, (s::strike_y[state.piece] - up[k] * far / 2 - 6) * unit,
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
