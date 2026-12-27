#include "display.h"

// The chosen key's pattern as a level that goes past Clawd as the line plays.
//
// Every step is a platform: higher for a higher note, wider for a longer note, white for an
// accent; it stands on dashed stilts (the artwork's black bars cut them), a slide reaches the
// next step by a stair, and a rest is water. The step that plays comes
// to Clawd's place and he lands on it, higher for an accent. The loop's end is joined to its
// start, where a post stands. In "rand" he leaps about the steps in sight, and the picture moves
// only when a leap goes out of it. In the edit view the picture follows the cursor. Above, a map
// shows the whole loop, up to 64 steps: lighter where the picture is, orange under Clawd's step.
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

// From step `from` to step `to` of a loop the shorter way round, forwards if both are as short.
static inline i32 around(i32 to, i32 from, i32 length) {
    i32 d = to - from;
    while (d * 2 > length) d -= length;
    while (d * 2 <= -length) d += length;
    return d;
}
enum { back_most = 4, ahead_most = 6, slots_before = 5 };
static inline bool in_sight(i32 off) { return off >= -back_most && off <= ahead_most; }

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
    text(frame, 8, sc::text_x * unit, sc::line_y * unit, unit, buffer);

    // Heights are spread over the whole line's range, an octave at least.
    i32 low = 127, high = -128;
    for (i32 i = 0; i < length; ++i) {
        if (pattern.step[i].gate == gate_rest) continue;
        const i32 h = height(pattern.step[i], scale);
        if (h < low) low = h;
        if (h > high) high = h;
    }
    const i32 range = high - low < 12 ? 12 : high - low;
    const auto top = [&](i32 i) {
        const Step& step = pattern.step[i];
        return step.gate == gate_rest ? sc::floor_y : sc::low_y - (height(step, scale) - low) * sc::spread / range;
    };

    // Which step the picture is at, and which one Clawd stands on.
    const i32 cursor = clamp(s.cursor, 0, length - 1);
    const i32 pos = here ? clamp(s.pos, 0, length - 1) : -1;
    const bool cut = fresh || state.key != chosen || state.base >= length || state.stand >= length;
    i32 base = s.edit ? cursor : here ? pos : 0;
    if (!s.edit && here && !cut && get(s, p_dir) == dir_random && in_sight(around(pos, state.base, length))) base = state.base;
    i32 stand = here && in_sight(around(pos, base, length)) ? pos : base;
    if (fresh) {
        state.started = 1;
        state.gone = 0;
        state.arc = 0;
        state.slip = 0;
        state.since = 30 * 1024;
    }
    const i32 to_x = sc::home_x + around(stand, base, length) * sc::pitch + sc::pitch / 2, to_y = top(stand);
    const i32 hop_time = 92;                                  // 0.09 s
    const bool stepped = here && s.step_serial != state.serial;
    if (cut || stepped || base != state.base || stand != state.stand) {
        const i32 moved = cut ? 0 : stepped && length == 1 ? 1 : around(base, state.base, length);
        const bool beside = !cut && moved >= -ahead_most && moved <= ahead_most;
        state.gone += static_cast<u32>(moved);
        state.from_slip = beside ? state.slip + moved * sc::pitch : 0;
        state.from_x = beside ? state.at_x : to_x;
        state.from_y = beside ? state.at_y : to_y - 20;
        state.since = cut && !here ? hop_time : 0;
        state.arc = pattern.step[stand].accent ? 14 : 8;
        state.key = chosen;
        state.base = base;
        state.stand = stand;
    } else state.since = clamp(state.since + dt, 0, 30 * 1024);
    state.serial = s.step_serial;
    const bool airborne = !still && state.since < hop_time;
    state.at_x = to_x; state.at_y = to_y; state.slip = 0;
    if (airborne) {
        const i32 u = state.since * 1024 / hop_time;                     // 0..1024 across the hop
        const i32 e = clawd::ease_out(u);
        state.at_x = (state.from_x + ((to_x - state.from_x) * e >> 10)) / 2 * 2;
        state.at_y = (state.from_y + ((to_y - state.from_y) * e >> 10) - (state.arc * 4 * u / 1024 * (1024 - u) >> 10)) / 2 * 2;      // in steps of 2 px
        // The picture moves in steps of 6 px: it is most of the nodes, and settles a frame sooner so.
        const i32 left = state.from_slip * (1024 - e) / 1024;
        state.slip = u == 0 ? left : (left + (left < 0 ? -3 : 3)) / 6 * 6;
    }

    // The map.
    i32 each = sc::map_wide * 256 / length;
    if (each > 28 * 256) each = 28 * 256;
    const i32 size = each >= 14 * 256 ? 2 : 1;
    for (i32 i = 0; i < steps_most; ++i) {
        const u32 node = sc::map + static_cast<u32>(i);
        if (i >= length || pattern.step[i].gate == gate_rest) { hide(frame, node); continue; }
        const Step& step = pattern.step[i];
        place(frame, node, (sc::map_x + (i * each >> 8)) * unit, (sc::map_low - (height(step, scale) - low) * sc::map_spread / range) * unit, size * unit,
              step.accent ? sc::shade_accent : in_sight(around(i, base, length)) ? sc::shade_plain : sc::shade_far, Paint::fill_and_stroke);
    }
    for (i32 i = 0; i < 3; ++i) {
        const u32 node = sc::mark + static_cast<u32>(i);
        if (16 * (i + 1) < length) place(frame, node, (sc::map_x + (16 * (i + 1) * each >> 8) - 1) * unit, 45 * unit, unit, 0, Paint::keep);
        else hide(frame, node);
    }
    place(frame, sc::here, (sc::map_x + (stand * each >> 8)) * unit, sc::map_floor * unit, size * unit, 0, Paint::keep);

    // The level. A step keeps its nodes while it goes past, so a move only shifts them.
    for (i32 n = 0; n < sc::slots; ++n) {
        const i32 k = n - slots_before;
        i32 i = (base + k) % length;
        if (i < 0) i += length;
        const i32 slot = static_cast<i32>((state.gone % static_cast<u32>(sc::slots) + static_cast<u32>(n)) % static_cast<u32>(sc::slots));
        const Step& step = pattern.step[i];
        const Step& next = pattern.step[i + 1 < length ? i + 1 : 0];
        const i32 x = sc::home_x + k * sc::pitch + state.slip, y = top(i);
        const bool on_screen = x > -sc::pitch && x < 480, shown = on_screen && step.gate != gate_rest;
        const u32 width = step.gate == gate_short ? 0 : step.gate == gate_half ? 1 : 2;
        const u32 shade = step.accent ? sc::shade_accent : sc::shade_plain;
        for (u32 g = 0; g < 3; ++g) {
            const u32 node = sc::platform + 3 * static_cast<u32>(slot) + g;
            if (shown && g == width) place(frame, node, x * unit, y * unit, unit, shade, Paint::fill_and_stroke);
            else hide(frame, node);
        }
        if (shown && y + sc::thick + 4 < sc::floor_y) place(frame, sc::stilts + static_cast<u32>(slot), (x + 2) * unit, (y + 2) * unit, unit, 0, Paint::keep);
        else hide(frame, sc::stilts + static_cast<u32>(slot));
        if (on_screen && step.gate == gate_rest) place(frame, sc::water + static_cast<u32>(slot), (x + 6) * unit, (sc::floor_y - 7) * unit, unit, 0, Paint::keep);
        else hide(frame, sc::water + static_cast<u32>(slot));
        // A slide's stair to the next step, halfway between the two heights.
        if (shown && step.gate == gate_slide && next.gate != gate_rest)
            place(frame, sc::link + static_cast<u32>(slot), (x + sc::long_width) * unit, ((y + top(i + 1 < length ? i + 1 : 0)) / 4 * 2) * unit,
                  unit, shade, Paint::fill_and_stroke);
        else hide(frame, sc::link + static_cast<u32>(slot));
        if (on_screen && i == 0) place(frame, sc::post + static_cast<u32>(slot), (x - 5) * unit, sc::post_y * unit, unit, 0, Paint::keep);
        else hide(frame, sc::post + static_cast<u32>(slot));
    }
    if (s.edit) place(frame, sc::cursor, (sc::home_x + state.slip) * unit, (sc::floor_y + 5) * unit, unit, 0, Paint::keep);
    else hide(frame, sc::cursor);

    // Clawd.
    for (u32 node = sc::body; node < sc::node_count; ++node) {
        const bool open_eye = node >= sc::eye_open && node < sc::eye_shut, shut_eye = node >= sc::eye_shut;
        if ((open_eye && airborne) || (shut_eye && !airborne)) { hide(frame, node); continue; }
        place(frame, node, state.at_x * unit, state.at_y * unit, unit, 0, Paint::keep);
    }
}
}
