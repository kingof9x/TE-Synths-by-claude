#include "display.h"

// The chosen key's pattern as a level, and Clawd hopping along it as the line plays.
//
// Every step is a platform: higher for a higher note (3 px a semitone), wider for a longer
// note, white for an accent; a slide reaches the next step by a stair. Steps past the
// pattern's length and rests have none. Clawd lands on the step that plays, higher for an
// accent. A line of more than 16 steps shows the 16 playing (or being edited), and the text at the
// bottom says which they are. He walks the ground when the key playing is not the one shown. The strip above
// shows the 24 keys: orange for the chosen one, underlined for the one playing.
//
// The header is the page's own, because what the encoders do changes: the page shown
// (make, play), the Shift row of that page, or the edit view. Nothing moves at rest.
namespace acidseq {
using namespace opxy::draw;
namespace sc = screen;

static inline char* put(char* out, const char* text) {
    while (*text) *out++ = *text++;
    *out = 0;
    return out;
}
static inline char* put_number(char* out, i32 value) {
    if (value < 0) { *out++ = '-'; value = -value; }
    char digits[6];
    u32 n = 0;
    do { digits[n++] = static_cast<char>('0' + value % 10); value /= 10; } while (value && n < 6);
    while (n) *out++ = digits[--n];
    *out = 0;
    return out;
}
static inline char* put_note(char* out, i32 note) {
    static const char names[12][3] = {"c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"};
    note = clamp(note, 0, 127);
    out = put(out, names[note % 12]);
    return put_number(out, note / 12 - 1);
}

// A value as the header shows it.
static inline void value_text(char* out, const State& s, u32 param) {
    const i32 v = get(s, param);
    static const char rates[5][6] = {"1/8", "1/8t", "1/16", "1/16t", "1/32"};
    static const char roots[13][4] = {"key", "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"};
    static const char changes[3][6] = {"step", "loop", "start"};
    static const char dirs[4][6] = {"fwd", "back", "pend", "rand"};
    switch (param) {
    case p_type: put(put(put_number(out, v), " "), ag_type_name(v)); break;
    case p_density: put(put_number(out, v), "%"); break;
    case p_octaves: put(out, range_names[clamp(v, 0, 4)]); break;
    case p_rate: put(out, rates[clamp(v, 0, 4)]); break;
    case p_root: put(out, roots[clamp(v, 0, 12)]); break;
    case p_scale: put(out, scales[clamp(v, 0, scale_count - 1)].name); break;
    case p_change: put(out, changes[clamp(v, 0, 2)]); break;
    case p_latch: put(out, v ? "latch" : "hold"); break;
    case p_fill: put(out, v ? "all" : "key"); break;
    case p_dir: put(out, dirs[clamp(v, 0, 3)]); break;
    default: put_number(out, v);
    }
}

static inline i32 platform_y(const Step& step, u32 scale) {
    return clamp(sc::zero_y - sc::px_per_semitone * height(step, scale), sc::top_y, sc::floor_y - 8);
}
static inline i32 key_x(u32 k) { return sc::key_x + sc::key_width * static_cast<i32>(k) + (k >= 12 ? sc::key_gap : 0); }

inline void display_reset(DisplayState& state) { state.started = 0; }

inline void display(DisplayState& state, const State& player, const opxy::player::Controls& controls,
                    const opxy::PlayerScreenInput& input, Frame& frame) {
    // The player may not have run yet on this track: show its first values.
    State first;
    if (!player.ready) {
        first = State();
        first_values(first);
    }
    const State& s = player.ready ? player : first;
    const bool fresh = !state.started;
    const bool still = input.reducedMotion();
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 205);
    const u32 chosen = s.chosen < key_count ? s.chosen : 0;
    const u32 scale = static_cast<u32>(clamp(get(s, p_scale), 0, scale_count - 1));
    Pattern pattern;
    pattern_for(pattern, s, chosen);
    const i32 length = clamp(pattern.length, 1, steps_most);
    const bool run = s.running && s.key >= 0;
    const bool here = run && static_cast<u32>(s.key) == chosen;

    // Which 16 steps to show: the ones being edited or playing, or for a moment the line's end after
    // the steps encoder moved it.
    const u32 line = chosen << 8 | static_cast<u32>(length);
    if (fresh) state.look = 0;
    else if (line != state.line) state.look = line >> 8 == state.line >> 8 ? 1536 : 0;
    else state.look = clamp(state.look - dt, 0, 1536);
    state.line = line;
    const i32 focus = s.edit ? clamp(s.cursor, 0, length - 1) : state.look > 0 ? length - 1 : here ? clamp(s.pos, 0, length - 1) : 0;
    const i32 view = focus / view_steps * view_steps;

    // The header.
    const bool shift = controls.isShiftHeld();
    const u32 row = (input.line() ? 4u : 0u) + (shift ? 8u : 0u);
    char buffer[40];
    for (u32 i = 0; i < 4; ++i) {
        const i32 x = (sc::text_x + sc::text_step * static_cast<i32>(i)) * unit;
        if (s.edit && !shift) {
            static const char names[4][8] = {"step", "note", "length", "accent"};
            static const char gates[gate_count][6] = {"rest", "short", "half", "long", "slide"};
            const u32 at = static_cast<u32>(clamp(s.cursor, 0, length - 1));
            const Step& step = pattern.step[at];
            text(frame, i, x, sc::name_y * unit, unit, names[i]);
            if (i == 0) put_number(buffer, static_cast<i32>(at) + 1);
            else if (i == 1) {
                // With the root on "key" the note depends on the key held: show the step's height instead.
                const i32 root = get(s, p_root);
                if (root) put_note(buffer, fixed_c + root - 1 + get(s, p_trans) + height(step, scale));
                else { const i32 h = height(step, scale); put_number(h > 0 ? put(buffer, "+") : buffer, h); }
            } else if (i == 2) put(buffer, gates[step.gate < gate_count ? step.gate : 0]);
            else put(buffer, step.accent ? "on" : "off");
        } else {
            text(frame, i, x, sc::name_y * unit, unit, limits[row + i].label);
            value_text(buffer, s, row + i);
        }
        text(frame, 4 + i, x, sc::value_y * unit, unit, buffer);
    }
    char* end = put(buffer, s.edit ? "edit  key " : shift ? "shift  key " : input.line() ? "play  key " : "make  key ");
    end = put_number(end, static_cast<i32>(chosen) + 1);
    if (run && !here) put_number(put(end, "  plays "), s.key + 1);
    else if (s.edit && s.edit_count >= edits_most) put(end, "  edits full");
    else if (length > view_steps) put_number(put(put_number(put(end, "  "), view + 1), "-"), clamp(length, 1, view + view_steps));
    text(frame, 8, sc::text_x * unit, sc::line_y * unit, unit, buffer);

    // The keys.
    place(frame, sc::chosen, key_x(chosen) * unit, sc::key_y * unit, unit, 0, Paint::keep);
    if (run) place(frame, sc::playing, key_x(static_cast<u32>(s.key)) * unit, (sc::key_y + 8) * unit, unit, 0, Paint::keep);
    else hide(frame, sc::playing);

    // The level.
    for (i32 n = 0; n < view_steps; ++n) {
        const i32 i = view + n;
        const Step& step = pattern.step[i];
        const bool shown = i < length && step.gate != gate_rest;
        const u32 width = step.gate == gate_short ? 0 : step.gate == gate_half ? 1 : 2;
        const i32 x = sc::column_x + sc::column_width * n + sc::inset, y = shown ? platform_y(step, scale) : 0;
        const u32 shade = step.accent ? sc::shade_accent : sc::shade_plain;
        for (u32 g = 0; g < 3; ++g) {
            const u32 node = sc::platform + 3 * static_cast<u32>(n) + g;
            if (shown && g == width) place(frame, node, x * unit, y * unit, unit, shade, Paint::fill_and_stroke);
            else hide(frame, node);
        }
        // A slide's stair to the next step, halfway between the two heights.
        const Step& next = pattern.step[i + 1 < length ? i + 1 : 0];
        if (shown && step.gate == gate_slide && i + 1 < length && n + 1 < view_steps && next.gate != gate_rest)
            place(frame, sc::link + static_cast<u32>(n), (x + sc::long_width) * unit,
                  ((y + platform_y(next, scale)) / 4 * 2) * unit, unit, shade, Paint::fill_and_stroke);
        else hide(frame, sc::link + static_cast<u32>(n));
    }
    const i32 cursor = clamp(s.cursor, 0, length - 1);
    if (s.edit) place(frame, sc::cursor, (sc::column_x + sc::column_width * (cursor - view) + 1) * unit, (sc::floor_y + 8) * unit, unit, 0, Paint::keep);
    else hide(frame, sc::cursor);

    // Clawd: on the step playing, on the cursor in the edit view, or at the start.
    const i32 stand = run ? clamp(s.pos, 0, length - 1) : s.edit ? cursor : view;
    const bool in_view = stand >= view && stand < view + view_steps;
    const i32 at = in_view ? stand : view;                       // the steps he plays are not shown: he waits at the first
    const Step& under = pattern.step[at];
    const bool on_platform = (!run || (here && in_view)) && under.gate != gate_rest;
    const i32 to_x = sc::column_x + sc::column_width * (at - view) + sc::column_width / 2;
    const i32 to_y = on_platform ? platform_y(under, scale) : sc::floor_y;
    if (fresh) {
        state.started = 1;
        state.serial = s.step_serial;
        state.since = 30 * 1024;
        state.from_x = state.at_x = to_x;
        state.from_y = state.at_y = to_y;
        state.arc = 0;
    }
    const i32 hop_time = 92;                                  // 0.09 s
    if (s.step_serial != state.serial) {
        state.serial = s.step_serial;
        state.from_x = state.at_x; state.from_y = state.at_y;
        state.since = 0;
        state.arc = on_platform && under.accent ? 14 : 8;
    }
    state.at_x = to_x; state.at_y = to_y;
    state.since = clamp(state.since + dt, 0, 30 * 1024);
    const bool airborne = !still && run && state.since < hop_time;
    i32 x = to_x, y = to_y;
    if (airborne) {
        const i32 u = state.since * 1024 / hop_time;                     // 0..1024 across the hop
        const i32 e = clawd::ease_out(u);
        x = state.from_x + ((to_x - state.from_x) * e >> 10);
        y = state.from_y + ((to_y - state.from_y) * e >> 10) - (state.arc * 4 * u / 1024 * (1024 - u) >> 10);
        x = x / 2 * 2; y = y / 2 * 2;                                    // in steps of 2 px
    }
    for (u32 node = sc::body; node < sc::node_count; ++node) {
        const bool open_eye = node >= sc::eye_open && node < sc::eye_shut, shut_eye = node >= sc::eye_shut;
        if ((open_eye && airborne) || (shut_eye && !airborne)) { hide(frame, node); continue; }
        place(frame, node, x * unit, y * unit, unit, 0, Paint::keep);
    }
}
}
