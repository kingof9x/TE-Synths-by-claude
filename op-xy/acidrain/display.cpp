#include "display.h"
#include "display_tables.h"
#include "clawd_motion.h"

// Clawd in the rain, under an acid smiley umbrella. Each note lands as rings on
// the water: cutoff sets their spacing, reso how many a note carries and decay
// how long they last. Env mod leans the rain and dew makes it pour. An accent
// turns Clawd's eyes to bolts and brings lightning. On each note Clawd hops and
// leans toward where it landed (clawd_motion.h). Nothing moves at rest.
//
// The picture is pixel art drawn with outlines (tools/make_panel.py). To keep the
// redraw small, rain drops fall a row at a time, each at its own pace, and rings
// grow in whole steps: only a few nodes change in any frame.
namespace acidrain {
using opxy::i32;
using opxy::u32;
using opxy::u8;
using namespace opxy::draw;
namespace s = screen;

const i32 second = 1024;      // Q10 seconds
const i32 flash = 174;        // an accent's bolts and lightning last 0.17 s
const i32 linger = 1536;      // the rain keeps falling 1.5 s after the last note
const i32 ring_step = 6;      // rings grow in steps of 6 px

enum Shade : u32 { black = 0, white = 1, light = 2, mid = 3, dim = 4, ring_white = 5, ring_light = 6, ring_mid = 7, ring_dim = 8 };

// 2^x for x in Q16, Q14 times 2^whole; x within -14..15 octaves.
static inline i32 power(i32 x) {
    i32 whole = x >> 16;
    const i32 position = x & 65535, index = position >> 11, fraction = position & 2047;
    i32 value = s::exp2[index] + ((s::exp2[index + 1] - s::exp2[index]) * fraction >> 11);
    while (whole > 0) { value <<= 1; --whole; }
    while (whole < 0) { value >>= 1; ++whole; }
    return value;
}
static inline u32 mix(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
static inline u32 choice(i32 value) { return static_cast<u32>((value < 0 ? 0 : value >> 16) * 3 >> 15); }
// A Q31 control as Q15, 0..32767.
static inline i32 knob(i32 value) { return value < 0 ? 0 : value >> 16; }

// --- Captions ------------------------------------------------------------------
static inline void put(char* out, u32& at, u32 n) {
    char digits[6];
    u32 count = 0;
    do { digits[count++] = static_cast<char>('0' + n % 10); n /= 10; } while (n && count < 6);
    while (count) out[at++] = digits[--count];
}
// Cutoff in Hz: 220, 802, 1.2k, 5.6k.
static inline void hertz(char* out, i32 value) {
    const i32 knob = value < 0 ? 0 : value >> 15;                  // Q16
    const u32 hz = static_cast<u32>(220 * power(static_cast<i32>((static_cast<u32>(knob) * 4782u) >> 10)) >> 14);  // 220 x 2^(4.67 knob)
    u32 at = 0;
    if (hz < 1000) {
        put(out, at, hz);
    } else {
        const u32 tenths = (hz + 50) / 100;
        put(out, at, tenths / 10);
        out[at++] = '.';
        out[at++] = static_cast<char>('0' + tenths % 10);
        out[at++] = 'k';
    }
    out[at] = 0;
}
// Decay in seconds: 0.2s to 2.0s.
static inline void seconds(char* out, i32 value) {
    const i32 knob = value < 0 ? 0 : value >> 15;
    const u32 tenths = static_cast<u32>((2 * power(static_cast<i32>((static_cast<u32>(knob) * 3402u) >> 10)) + 8192) >> 14);
    u32 at = 0;
    put(out, at, tenths / 10);
    out[at++] = '.';
    out[at++] = static_cast<char>('0' + tenths % 10);
    out[at++] = 's';
    out[at] = 0;
}
// pH: 2.0 to 7.0.
static inline void acidity_caption(char* out, i32 value) {
    const u32 tenths = 20 + ((static_cast<u32>(value < 0 ? 0 : value) >> 16) * 50 + 16384) / 32767;
    u32 at = 0;
    put(out, at, tenths / 10);
    out[at++] = '.';
    out[at++] = static_cast<char>('0' + tenths % 10);
    out[at] = 0;
}
static inline void enum_caption(char* out, i32 value) {
    const char* const labels[3] = {"off", "on", "auto"};
    copy(out, header_capacity, labels[choice(value)]);
}

// --- Reset ---------------------------------------------------------------------
inline void display_reset(DisplayState& state) {
    state.header.reset();
    state.notes.reset();
    state.started = 0;
}

static inline void restart(DisplayState& state, const Input& input) {
    const PageHeader header = state.header;
    const NoteTracker notes = state.notes;
    state = DisplayState();
    state.header = header;
    state.notes = notes;
    state.started = 1;
    state.track = input.track;
    state.serial = input.note_on_serial;
    state.since_note = 12 * second;
    state.since_accent = 12 * second;
    for (u32 i = 0; i < s::ring_count; ++i) state.rings[i].age = -1;
    for (u32 i = 0; i < s::drop_count; ++i) state.drop_row[i] = s::drop_start[i];
}

// --- The frame -----------------------------------------------------------------
inline void display(DisplayState& state, const Input& input, Frame& frame) {
    // The header: both pages, captions in real units.
    const char* const titles[8] = {"cutoff", "reso", "env mod", "decay", "accent", "slide", "ph", "dew"};
    char values[8][header_capacity];
    hertz(values[0], input.slots[0]);
    header_amount(values[1], header_capacity, input.slots[1]);
    header_amount(values[2], header_capacity, input.slots[2]);
    seconds(values[3], input.slots[3]);
    enum_caption(values[4], input.slots[4]);
    enum_caption(values[5], input.slots[5]);
    acidity_caption(values[6], input.slots[6]);
    header_amount(values[7], header_capacity, input.slots[7]);
    page_header(state.header, input, frame, titles, values, s::header);

    const NoteEvents events = state.notes.update(input);
    (void)events;
    const bool fresh = !state.started || state.track != input.track;
    if (fresh) restart(state, input);
    const bool still = input.reduced_motion != 0;
    const i32 dt = fresh ? 0 : clamp(input.elapsed, 0, 205);
    const bool held = input.held_notes != 0 && input.held_notes <= 128;
    // The sound controls, Q15.
    const i32 cutoff = knob(input.slots[0]), reso = knob(input.slots[1]), env = knob(input.slots[2]);
    const i32 length = knob(input.slots[3]), dew = knob(input.slots[7]);

    // Note starts: the same humidity as the engine decides which are accented.
    u32 started = fresh ? 0 : input.note_on_serial - state.serial;
    state.serial = input.note_on_serial;
    if (started > 4) started = 4;
    state.since_note = clamp(state.since_note + dt, 0, 12 * second);
    state.since_accent = clamp(state.since_accent + dt, 0, 12 * second);
    for (u32 n = 0; n < started; ++n) {
        const u32 serial = input.note_on_serial - (started - 1 - n);
        const u32 blocks = static_cast<u32>(state.since_note) * 689u >> 10;  // 44100 / 64 blocks a second
        state.since_note = 0;
        const RainNote rain = rain_note(state.rain, blocks, input.slots[6], input.slots[7]);
        const u32 a = choice(input.slots[4]);
        const bool accented = a == 1 || (a == 2 && rain.accent);
        const u32 h = mix(serial * 0x9e3779b9u + 17);
        if (!still) {
            // Where it lands: a hash of the note counter, across the water.
            Ring& ring = state.rings[state.next_ring++ % s::ring_count];
            ring.x = s::centre_x - 190 + static_cast<i32>((h & 1023) * 380 >> 10);
            ring.age = 0;
            ring.accent = accented;
            state.lean.to(ring.x < s::centre_x ? -unit : unit);
        }
        if (accented) {
            state.since_accent = 0;
            state.side = h >> 10 & 1;
        }
    }
    const bool accent = state.since_accent < flash;

    // How hard it rains: up quickly on a note, away slowly once the playing stops.
    const bool raining = held || state.since_note < linger;
    state.wet = clamp(state.wet + (raining ? dt * 4 : -dt), 0, unit);

    // Rings: a note's train spreads from where it landed, a step at a time.
    const i32 life = 307 + (length * 1126 >> 15);            // 0.3 to 1.4 s
    const i32 count = 1 + (reso * 4 >> 15);                   // 1 to 4 rings a note
    const i32 gap = 7 + ((32767 - cutoff) * 18 >> 15);        // 7 to 25 px between them
    for (u32 r = 0; r < s::ring_count; ++r) {
        Ring& ring = state.rings[r];
        const bool alive = ring.age >= 0 && ring.age < life;
        for (u32 q = 0; q < s::ring_parts; ++q) {
            const u32 node = s::ring + r * s::ring_parts + q;
            i32 radius = alive ? (ring.age * 72 >> 10) - static_cast<i32>(q) * gap : 0;
            radius = clamp(radius / ring_step * ring_step, 0, 2 * s::ring_radius);
            if (!alive || static_cast<i32>(q) >= count || radius < ring_step) {
                hide(frame, node);
                continue;
            }
            // It fades through the greys as it ages; an accent's rings start white.
            const u32 shade = ring.accent && ring.age * 2 < life ? ring_white
                            : ring.age * 10 < life * 4 ? ring_light
                            : ring.age * 10 < life * 7 ? ring_mid : ring_dim;
            place(frame, node, ring.x * unit, s::ring_y * unit, radius * unit / s::ring_radius, shade, Paint::stroke);
        }
        if (alive) ring.age += dt;
        if (ring.age >= life) ring.age = -1;
    }

    // Rain: each drop steps down its column at its own pace. Dew sets how many
    // fall; env mod leans them, up to 8 px sideways a row.
    const u32 falling = static_cast<u32>(state.wet * (10 + (dew * 18 >> 15)) >> 10);
    const i32 lean = clamp(env * 9 >> 15, 0, 8);
    for (u32 i = 0; i < s::drop_count; ++i) {
        const u32 node = s::rain + i;
        if (!still && state.wet) {
            state.drop_time[i] = static_cast<u8>(state.drop_time[i] + (dt > 200 ? 200 : dt));
            while (state.drop_time[i] >= s::drop_period[i]) {
                state.drop_time[i] = static_cast<u8>(state.drop_time[i] - s::drop_period[i]);
                state.drop_row[i] = static_cast<u8>(state.drop_row[i] + 1 >= s::rows ? 0 : state.drop_row[i] + 1);
            }
        }
        const i32 row = state.drop_row[i];
        i32 x = s::drop_x[i] - lean * row;
        if (x < 0) x += 480;
        const i32 y = s::rain_top + s::row_step * row;
        const bool covered = x > s::umbrella_left && x < s::umbrella_right && y > s::umbrella_top;
        if (i >= falling || row >= s::rows_shown || covered) {
            hide(frame, node);
            continue;
        }
        place(frame, node, x * unit, y * unit, unit, i % 3 ? mid : light, Paint::fill_and_stroke);
        const Turn tilt = {s::lean_cos[lean], s::lean_sin[lean]};
        turn(frame, node, tilt);
    }
    if (!still && state.wet) state.clock += static_cast<u32>(dt);

    // Clawd hops on each note and leans toward where it landed, blinks now and
    // then while it rains, and an accent turns the eyes to bolts.
    if (still) state.lean = clawd::Lean(); else state.lean.step(dt);
    const clawd::Pose body = clawd::pose(s::centre_x, s::feet_y, state.lean, still ? -1 : state.since_note);
    const bool blink = !still && state.wet && state.clock % 3482 < 133;
    place(frame, s::body, body.x, body.y, unit, 0, Paint::keep);
    turn(frame, s::body, body.turn);
    const u32 eyes = accent ? s::eye_bolt : blink ? s::eye_shut : s::eye_open;
    for (u32 eye = s::eye_open; eye <= s::eye_bolt; eye += 2)
        for (u32 k = 0; k < 2; ++k) {
            if (eye != eyes) { hide(frame, eye + k); continue; }
            // The eyes look the way Clawd leans: 3 px further across.
            place(frame, eye + k, body.x + state.lean.amount * 3, body.y, unit, 0, Paint::keep);
            turn(frame, eye + k, body.turn);
        }
    if (accent && !still) place(frame, s::lightning, (state.side ? 390 : 90) * unit, 108 * unit, unit, 0, Paint::keep);
    else hide(frame, s::lightning);
}
}
