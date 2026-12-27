#include "display.h"

// The tape has got out: the machine at the left whips it over to a heap of coils, as
// many as Feedback lets you hear repeats of, that never lies still while the tape
// sounds. Clawd stands on the heap, whirls a loop of it overhead, and is thrown up by
// each sound that goes in. The sound rides over in the time the echo takes, then runs
// down one coil a repeat, dimmer each time. Tone sets the tape's shade: dark, open or
// thin. Nothing moves at rest.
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
    const u32 rows = 2 + static_cast<u32>((feedback * 3 + 16384) >> 15);      // the heap's coils
    const u32 shade = tone < 13107 ? 0 : tone > 19660 ? 4 : 2;              // the tape's, and one on the coils' behind it

    // Everything sways by one clock that runs while the tape sounds: 1024 a second.
    if (sounding) state.angle = (state.angle + dt) & 0xffffff;
    const i32 t = state.angle, since = state.hits.latest();
    const i32 kick = still || since >= 384 ? 0 : (384 - since) * (384 - since) / 144;        // 1024 as a sound goes in

    // The spools: the more feedback, the more has come off the first. They turn in steps of 15 degrees.
    for (u32 k = 0; k < 2; ++k) {
        const i32 x = (s::spool_x[k]) * unit, wound = k ? 560 + feedback * 400 / 32768 : 1000 - feedback * 400 / 32768;
        place(frame, s::spool + k, x, s::spool_y * unit, wound, shade, Paint::fill_and_stroke);
        place(frame, s::spoke + k, x, s::spool_y * unit, unit, 0, Paint::keep);
        turn(frame, s::spoke + k, rotation(t / 48 % 24 * 150));
    }
    const bool in = !still && since < 142;
    for (u32 k = 0; k < 2; ++k) if (in) place(frame, s::flash + k, 0, 0, unit, 0, Paint::keep); else hide(frame, s::flash + k);
    place(frame, s::haze, s::heap_x * unit, s::haze_y * unit, unit + kick / 128 * 24, 0, Paint::keep);

    // The coils: each slides, bobs, breathes and rocks at its own pace. They take turns, half of them a frame.
    state.turn ^= 1;
    for (u32 r = 0; r < s::row_count; ++r) {
        const u32 node = s::row_node[r];
        if (r >= rows) { hide(frame, node); continue; }
        if (!fresh && ((r ^ state.turn) & 1) != 0) {                        // its place holds, its shade may change
            if (frame.nodes[node].x != opxy::draw::hidden_x * unit) { opxy::draw::shade(frame, node, shade + (r == 2 || r == 4), Paint::fill_and_stroke); continue; }
        }
        const i32 k = static_cast<i32>(r), way = r & 1 ? 1 : -1;
        const i32 x = s::heap_x * unit + way * swing(t * 3 / 8 + k * 300) * 14, y = (s::ground - s::lift * k) * unit + swing(t * 5 / 8 + k * 210) * 3 - kick * k * 2;
        place(frame, node, x, y, unit + swing(t / 2 + k * 370) * 45 / 1024, shade + (r == 2 || r == 4), Paint::fill_and_stroke);
        turn(frame, node, rotation(way * swing(t * 3 / 4 + k * 140) * 25 / 1024));
    }
    // The flight over, whipping, to the top of the heap.
    const i32 drop = 8 + (5 - static_cast<i32>(rows)) * 6;                  // degrees
    const auto lean = rotation(drop * 10 + swing(t * 7 / 8) * 45 / 1024 - kick * 50 / 1024);
    place(frame, s::tape, s::slot_x * unit, s::slot_y * unit, unit, shade, Paint::fill_and_stroke);
    turn(frame, s::tape, lean);

    // Each sound: over to the heap, then down one coil a repeat.
    for (u32 h = 0; h < s::bulge_count; ++h) {
        const i32 age = state.hits.age[h];
        const u32 pass = static_cast<u32>(age / every);
        if (age >= fxpage::Hits::far || pass > rows) { hide(frame, s::bulge + h); continue; }
        const i32 along = (age - static_cast<i32>(pass) * every) * s::steps * 1024 / every, step = along >> 10, part = along & 1023;
        const u32 row = pass ? rows - pass : 0;
        const opxy::i16 (*const way)[2] = pass ? s::coil[row] : s::flight;
        const i32 ax = way[step][0] * 1024 + (way[step + 1][0] - way[step][0]) * part, ay = way[step][1] * 1024 + (way[step + 1][1] - way[step][1]) * part;
        const auto& on = frame.nodes[pass ? s::row_node[row] : s::tape];
        const i32 px = ax >> 4, py = ay >> 4;                               // turned and scaled with the tape it runs on
        const i32 x = on.x + ((px * on.cos - py * on.sin) >> 10) * (on.scale >> 2) / 16, y = on.y + ((px * on.sin + py * on.cos) >> 10) * (on.scale >> 2) / 16;
        const u32 dim = pass < s::mark_shades ? pass : s::mark_shades - 1;
        place(frame, s::bulge + h, x, y, unit - static_cast<i32>(dim) * 130, s::mark_shade + dim, Paint::fill_and_stroke);
        turn(frame, s::bulge + h, rotation(pass && (row & 1) ? 1800 : 0));
    }
    // Scraps of tape fly up from the heap on each sound.
    const i32 feet = (s::ground - s::lift * static_cast<i32>(rows - 1) + 6) * unit;
    for (u32 k = 0; k < s::scrap_count; ++k) {
        if (still || since >= 900) { hide(frame, s::scrap + k); continue; }
        static const i32 aim[4] = {-130, -62, 74, 140};
        const i32 x = (s::heap_x + (k & 2 ? 48 : -48)) * unit + aim[k] * since * 3 / 4, up = since * (1400 - since) / 512 * 110;
        place(frame, s::scrap + k, clamp(x, 0, 470 * unit), feet - 20 * unit - up, unit, shade, Paint::fill_and_stroke);
        turn(frame, s::scrap + k, rotation(since * 4 % 3600 * (k & 1 ? 1 : -1)));
    }

    // Clawd dances on the heap and is thrown up by each sound; the headphones go along.
    if (sounding) state.lean.to(swing(t * 3 / 8 + 200));
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    clawd::Pose body = clawd::pose(s::heap_x, 0, state.lean, -1);
    body.x += swing(t / 4) * 14;
    const i32 thrown = still || since >= 430 ? 0 : since * (430 - since) * 24 / 45;           // up to 24 px, and down
    body.y = feet - swing(t * 5 / 8) * 2 - thrown;
    const bool blink = !still && since < 266;
    for (u32 node = s::body; node < s::loop; ++node) {
        const bool open_eye = node >= s::eye_open && node < s::eye_shut, shut_eye = node >= s::eye_shut && node < s::phones;
        if ((open_eye && blink) || (shut_eye && !blink)) { hide(frame, node); continue; }
        const i32 x = body.x + (open_eye || shut_eye ? state.lean.amount * 3 : 0);
        place(frame, node, x, body.y, unit, 0, Paint::keep);
        turn(frame, node, body.turn);
    }
    // The loop it whirls overhead, and the glint that runs round it.
    const i32 loop_y = clamp(body.y - 64 * unit, 54 * unit, 200 * unit), wide = unit + kick / 5;
    place(frame, s::loop, body.x, loop_y, wide, shade, Paint::fill_and_stroke);
    turn(frame, s::loop, rotation(swing(t * 3 / 2) * 70 / 1024));
    place(frame, s::loop + 1, body.x + swing(t * 2 + 256) * 46 * (wide >> 4) / 64, loop_y + swing(t * 2) * 8, unit, 0, Paint::keep);
}
}
