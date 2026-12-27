// seq_core.h: the acid sequencer's generator and step player, with nothing of the OP-1 in it, so that the
// same code runs in the pack and in the tests on a computer.
//
// The rules the OP-1 Field sets for a pack hold here too: no division (multiply-and-shift instead), no
// floating point, no 64-bit arithmetic, no memset or other runtime calls (no struct is cleared by `= {}`).
//
// What it does:
//   - Every key of the keyboard holds a pattern of its own, 24 in all, the way the unit's finger sequencer
//     keeps one for each key: the key held is the pattern playing, and another key changes to its pattern on
//     the next step, at the end of the loop, or from its first step (the "change" value).
//   - A pattern is up to 64 steps (four bars). Each step has four parts, each made from its own seed:
//       note    a degree of the chosen scale (0 the root)
//       octave  -1 to +2, within the chosen range
//       accent  on or off
//       gate    rest, short, half, long or slide
//   - The pattern is a pure function of its key's four seeds and four values (type, density, steps, octave
//     range), so turning type, density or the octave range changes the same pattern gradually, and the same
//     seeds always give the same pattern. "Generate" changes the seeds of the parts that are not locked.
//   - The 64 types: 1 to 16 go from a free walk to classic acid; 17 to 64 are six families of eight (pulse, jump,
//     climb, arp, riff, call), each of the eight with a rhythm and a cell length of its own.
//   - The player turns the pattern into notes on the 96-pulses-a-quarter clock: a step is a 16th (24
//     pulses), with swing (50 straight, under it every second 16th late, over it early), direction, length and jitter. A note whose gate runs past the next step
//     overlaps it, so the acid rain engine slides into the next note; a slide into the same pitch is a tie.
//     Accented notes go out at velocity 100 or more, the others below 100, which is how acid rain reads accent.

#ifndef ACID_SEQ_CORE_H
#define ACID_SEQ_CORE_H

namespace acidseq {

typedef unsigned int u32;
typedef int i32;
typedef unsigned char u8;
typedef signed char i8;

enum { STEPS = 64, TYPES = 64, KEYS = 24, SCALES = 12, PULSES_STEP = 24 };
enum { GATE_REST = 0, GATE_SHORT = 1, GATE_HALF = 2, GATE_LONG = 3, GATE_SLIDE = 4 };
enum { LOCK_NOTES = 1, LOCK_ACCENTS = 2, LOCK_GATES = 4, LOCK_OCTAVES = 8 };
enum { DIR_FORWARD = 0, DIR_BACKWARD = 1, DIR_PENDULUM = 2, DIR_RANDOM = 3 };
enum { MODE_HOLD = 0, MODE_LATCH = 1 };
enum { CHANGE_STEP = 0, CHANGE_BAR = 1, CHANGE_RESTART = 2 };   // when another key's pattern takes over
enum { ROOT_KEY = 0, ROOT_C = 1, FIXED_C = 36 };               // root 0: the key held; 1 to 12: C2 to B2
static const u32 NEVER = 0xffffffffu;

// The knob values, in the order the pages show them (four a page).
enum Param {
    TYPE, DENSITY, LENGTH, RANGE,          // page 1 "make": the chosen key's own four
    ACCENT, GATE, SWING, SCALE,            // page 2 "feel"
    ROOT, TRANSPOSE, DIRECTION, JITTER,    // page 3 "play"
    CHANGE, LOCK, EVERY, MODE,             // page 4 "keys"
    PARAMS
};
enum { KEY_PARAMS = 4 };                   // the first four are kept with each key's pattern, the rest once

struct Limits { i32 low, high, first; char name[8]; };

static const Limits LIMITS[PARAMS] = {
    { 1, TYPES, 10, "type" }, { 0, 100, 70, "density" }, { 1, STEPS, 16, "steps" },   { 0, 4, 2, "octaves" },
    { 0, 100, 60, "accent" }, { 1, 200, 100, "gate" }, { 0, 100, 50, "swing" },   { 0, SCALES - 1, 0, "scale" },
    { 0, 12, ROOT_C, "root" }, { -24, 24, 0, "trans" }, { 0, 3, 0, "dir" },      { 0, 100, 0, "jitter" },
    { 0, 2, 0, "change" },   { 0, 15, 0, "lock" },     { 0, 5, 0, "auto" },      { 0, 1, 0, "play" },
};

// The octave ranges the "octaves" knob picks: lowest and highest octave a step may take.
static const i8 RANGE_LOW[5] = { 0, 0, -1, 0, -1 };
static const i8 RANGE_HIGH[5] = { 0, 1, 1, 2, 2 };

// Bars between automatic generations, for the "auto" knob (0 off).
static const u8 EVERY_BARS[6] = { 0, 1, 2, 4, 8, 16 };

struct Scale { u8 count; u8 tones[12]; char name[8]; };

static const Scale SCALE_LIST[SCALES] = {
    { 7, { 0, 2, 3, 5, 7, 8, 10 }, "minor" },
    { 7, { 0, 1, 3, 5, 7, 8, 10 }, "phrygn" },
    { 7, { 0, 2, 3, 5, 7, 9, 10 }, "dorian" },
    { 7, { 0, 2, 3, 5, 7, 8, 11 }, "harmmin" },
    { 5, { 0, 3, 5, 7, 10 }, "pentmin" },
    { 6, { 0, 3, 5, 6, 7, 10 }, "blues" },
    { 7, { 0, 2, 4, 5, 7, 9, 10 }, "mixolyd" },
    { 7, { 0, 2, 4, 5, 7, 9, 11 }, "major" },
    { 5, { 0, 2, 4, 7, 9 }, "pentmaj" },
    { 7, { 0, 2, 4, 6, 7, 9, 11 }, "lydian" },
    { 7, { 0, 1, 3, 5, 6, 8, 10 }, "locrian" },
    { 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, "chroma" },
};

struct Step { i8 degree; i8 octave : 3; u8 accent : 1, gate : 3; };   // two bytes, as 24 keys of 64 are kept three times
struct Pattern { Step step[STEPS]; u8 length; };            // length: the steps of the loop, 1 to 64
struct Seeds { u32 notes, accents, gates, octaves; };
struct KeyPattern { Seeds seeds; u8 type, density, length, range; };   // what one key keeps: twenty bytes

// ------------------------------------------------------------------ numbers

// A well-mixed 32-bit hash (one of the "lowbias32" family): equal inputs, equal outputs.
static inline u32 mix(u32 x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

// The random number for one step of one part: the same seed, step and salt always give the same number.
static inline u32 roll(u32 seed, u32 step, u32 salt) {
    return mix(seed ^ mix(step * 0x9e3779b9u + salt * 0x85ebca6bu + 1u));
}

// 0 to n-1 from a random number, with no division (n at most 65535).
static inline u32 below(u32 r, u32 n) {
    return ((r >> 16) * n) >> 16;
}

// x / 100, rounded down: exact for x from 0 to 43,698, far past the 5,400 used here.
static inline i32 hundredth(i32 x) {
    return (i32)(((u32)x * 5243u) >> 19);
}

static inline i32 clamp(i32 v, i32 low, i32 high) {
    return v < low ? low : v > high ? high : v;
}

// The semitones of a scale degree above the root; degrees below 0 or past the scale go down or up octaves.
static inline i32 semitones(i32 degree, u32 scale) {
    const Scale& s = SCALE_LIST[scale < (u32)SCALES ? scale : 0u];
    i32 count = s.count, octave = 0;
    while (degree < 0) { degree += count; --octave; }
    while (degree >= count) { degree -= count; ++octave; }
    return (i32)s.tones[degree] + 12 * octave;
}

// ------------------------------------------------------------------ the generator

// The types. 1 to 16 are one scale: the chance in 16 that a step follows the acid habits below rather than wandering
// freely; each part rolls that chance on its own, from its own seed. From 17 on a type is a family and one of its
// eight kinds, and the kind picks the rhythm and the cell, the steps after which the family's figure comes round.
enum { ACID_MOST = 16, FAMILY_BITS = 3 };
enum Family { PULSE, JUMP, CLIMB, ARP, RIFF, CALL };
static const char TYPE_NAME[TYPES >> FAMILY_BITS][6] = { "free", "acid", "pulse", "jump", "climb", "arp", "riff", "call" };

struct Kind { unsigned short rhythm; u8 cell, slide, over, half; };   // the gates: chances in 100, added up
static const Kind KINDS[8] = {
    { 0x5555, 4, 8, 28, 70 },     // x.x.x.x.x.x.x.x.  eighths
    { 0xcccc, 8, 20, 45, 75 },    // ..xx..xx..xx..xx  off the beat
    { 0xdddd, 6, 14, 34, 66 },    // x.xxx.xxx.xxx.xx  gallop
    { 0x4949, 3, 26, 60, 84 },    // x..x..x.x..x..x.  three, three, two
    { 0x1449, 5, 18, 62, 90 },    // x..x..x...x.x...  clave
    { 0xeeee, 7, 10, 24, 50 },    // .xxx.xxx.xxx.xxx  the beat left out
    { 0xa529, 8, 46, 72, 90 },    // x..x.x..x.x..x.x  pushed, and full of slides
    { 0x4693, 16, 4, 12, 34 },    // xx..x..x.xx...x.  broken and short
};
static inline Family family(i32 type) { return (Family)((type - ACID_MOST - 1) >> FAMILY_BITS); }
static inline const Kind& kind(i32 type) { return KINDS[(type - 1) & 7]; }
static inline bool on_rhythm(const Kind& k, u32 i) { return (k.rhythm >> (i & 15u)) & 1u; }

// The step of its cell that step i is, with no division.
static inline u32 within(u32 i, u32 cell) {
    while (i >= cell) i -= cell;
    return i;
}

static inline bool acid_step(u32 seed, u32 i, i32 type, u32 salt) {
    return below(roll(seed, i, salt), 16) < (u32)type;
}

// A bass line's habits: mostly the root (more on the beat), repeats, then the fifth, the third, the seventh, the
// fourth, the second and the sixth. r is 0 to 99.
static i32 acid_degree(u32 r, u32 i, i32 previous) {
    u32 root = (i & 3u) == 0 ? 55u : 36u;
    i32 degree = r < root ? 0 : r < root + 14 ? previous : r < root + 26 ? 4 : r < root + 36 ? 2
               : r < root + 44 ? 6 : r < root + 52 ? 3 : r < root + 58 ? 1 : 5;
    return degree > 7 || degree < 0 ? 0 : degree;
}

// The note of a step of the families, 17 to 64. `r` is the step's own roll, 0 to 99.
static i32 family_degree(u32 seed, u32 i, i32 type, u32 r) {
    const u32 cell = kind(type).cell, at = within(i, cell), bar = i >> 4;
    static const i8 COLOUR[4] = { 2, 4, 6, 1 };                       // the notes that are not the root
    static const i8 CHORD[4] = { 0, 2, 4, 7 };
    static const i8 MOVES[4] = { 3, 4, 5, -2 };                       // where a bar's chord may move to
    switch (family(type)) {
    case PULSE:                                                       // the root, with a turn at the bar's end
        return r < ((i & 15u) < 12u ? 90u : 45u) ? 0 : COLOUR[below(roll(seed, i, 3), 4)];
    case JUMP:                                                        // root and fifth: the octaves do the work
        return r < 72 ? 0 : r < 90 ? 4 : 6;
    case CLIMB: {                                                     // a run up or down the scale, round and round
        const bool falls = below(roll(seed, bar, 12), 100) < 35;
        const i32 rung = clamp((i32)(falls ? cell - 1u - at : at), 0, 8);
        return r < 12 ? 0 : rung;
    }
    case ARP: {                                                       // chord tones; the second bar on may change chord
        const u32 turn = below(roll(seed, 0, 12), 4), way = below(roll(seed, 1, 12), 2);
        const u32 tone = way ? turn - at : turn + at;
        const i32 move = (bar & 1u) ? MOVES[below(roll(seed, bar, 13), 4)] : 0;
        return clamp(CHORD[tone & 3u] + move, -3, 9);
    }
    case RIFF:                                                        // a short figure repeated, a step changed now and then
        if (i >= cell && r < 10) return COLOUR[below(roll(seed, i, 3), 4)];
        return at == 0 ? 0 : acid_degree(below(roll(seed, at, 14), 100), at | 1u, 4);
    default: {                                                        // call: half a bar asked, the other half answers it
        const u32 ask = i & 7u;
        const i32 said = ask == 0 ? 0 : acid_degree(below(roll(seed, within(ask, cell), 14), 100), ask | 1u, 2);
        if (!(i & 8u)) return said;
        return clamp(said + (i32)below(roll(seed, bar, 15), 6) - 1, -3, 9);
    }
    }
}

static void make_notes(Pattern& p, u32 seed, i32 type) {
    i32 previous = 0;
    for (u32 i = 0; i < (u32)STEPS; ++i) {
        u32 r = below(roll(seed, i, 1), 100);
        i32 degree;
        if (type > ACID_MOST) {
            degree = family_degree(seed, i, type, r);
        } else if (acid_step(seed, i, type, 2)) {
            degree = acid_degree(r, i, previous);
        } else {
            // Free: half the time a leap of up to four degrees from the last note, else any degree of the octave.
            u32 q = roll(seed, i, 3);
            if (r < 50) degree = previous + (i32)below(q, 9) - 4;
            else degree = (i32)below(q, 8);
            degree = clamp(degree, -3, 9);
        }
        p.step[i].degree = (i8)degree;
        previous = degree;
    }
}

// The octave of a step of the families. r is 0 to 99, from the step or, for a figure that comes round, its cell.
static i32 family_octave(u32 seed, u32 i, i32 type) {
    const u32 cell = kind(type).cell;
    const u32 r = below(roll(seed, i, 4), 100), figure = below(roll(seed, within(i, cell), 16), 100);
    switch (family(type)) {
    case PULSE: return r < 92 ? 0 : 1;
    case JUMP: return figure < 45 ? 0 : figure < 85 ? 1 : figure < 93 ? -1 : 2;
    case CLIMB: return r < 94 ? 0 : 1;
    case ARP: return figure < 70 ? 0 : 1;
    case RIFF: return figure < 66 ? 0 : figure < 90 ? 1 : -1;
    default: return !(i & 8u) ? 0 : below(roll(seed, i >> 4, 16), 100) < 50 ? 1 : 0;
    }
}

static void make_octaves(Pattern& p, u32 seed, i32 type, i32 range) {
    i32 low = RANGE_LOW[clamp(range, 0, 4)], high = RANGE_HIGH[clamp(range, 0, 4)];
    for (u32 i = 0; i < (u32)STEPS; ++i) {
        u32 r = below(roll(seed, i, 4), 100);
        i32 octave;
        if (type > ACID_MOST) {
            octave = family_octave(seed, i, type);
        } else if (acid_step(seed, i, type, 5)) {
            // Acid: at home mostly, with jumps up an octave and now and then down or up two.
            octave = r < 66 ? 0 : r < 88 ? 1 : r < 96 ? -1 : 2;
        } else {
            octave = low + (i32)below(roll(seed, i, 6), (u32)(high - low + 1));
        }
        p.step[i].octave = (i8)clamp(octave, low, high);
    }
}

static void make_accents(Pattern& p, u32 seed, i32 type) {
    for (u32 i = 0; i < (u32)STEPS; ++i) {
        u32 r = below(roll(seed, i, 7), 100), chance;
        if (type > ACID_MOST) {
            // The families accent their rhythm, the same steps every bar but for a few.
            const Kind& k = kind(type);
            if (i >= 16u && below(roll(seed, i, 8), 100) < 85) r = below(roll(seed, i & 15u, 7), 100);
            chance = !on_rhythm(k, i) ? 10u : (i & 3u) ? 42u : 26u;
        } else chance = acid_step(seed, i, type, 8) ? ((i & 1u) ? 36u : 24u) : 25u;   // acid leans on the off-beats
        p.step[i].accent = r < chance ? 1 : 0;
    }
}

// Density is a percentage: 0 the first step alone, 100 every step. Each step has its own threshold, so density adds
// notes one by one and never moves the others. In the families the steps of the rhythm come in first, all of them by
// 50 %, and the ones between after that.
static void make_gates(Pattern& p, u32 seed, i32 type, i32 density) {
    for (u32 i = 0; i < (u32)STEPS; ++i) {
        const Kind& k = kind(type);
        const u32 r9 = roll(seed, i, 9);
        const u32 threshold = type <= ACID_MOST ? below(r9, 100) : on_rhythm(k, i) ? below(r9, 50) : 50u + below(r9, 50);
        u8 gate = GATE_REST;
        if (i == 0 || threshold < (u32)density) {
            u32 r = below(roll(seed, i, 10), 100);
            if (type > ACID_MOST) gate = r < k.slide ? GATE_SLIDE : r < k.over ? GATE_LONG : r < k.half ? GATE_HALF : GATE_SHORT;
            else if (acid_step(seed, i, type, 11)) gate = r < 24 ? GATE_SLIDE : r < 50 ? GATE_LONG : r < 76 ? GATE_HALF : GATE_SHORT;
            else gate = r < 10 ? GATE_SLIDE : r < 40 ? GATE_LONG : r < 70 ? GATE_HALF : GATE_SHORT;
        }
        p.step[i].gate = gate;
    }
}

static void build(Pattern& p, const Seeds& s, const i32* params) {
    i32 type = clamp(params[TYPE], 1, TYPES);
    make_notes(p, s.notes, type);
    make_octaves(p, s.octaves, type, params[RANGE]);
    make_accents(p, s.accents, type);
    make_gates(p, s.gates, type, clamp(params[DENSITY], 0, 100));
    p.length = (u8)clamp(params[LENGTH], 1, STEPS);
}

// A key's pattern from what the key keeps.
static void build(Pattern& p, const KeyPattern& k) {
    i32 params[KEY_PARAMS];
    params[TYPE] = k.type; params[DENSITY] = k.density; params[LENGTH] = k.length; params[RANGE] = k.range;
    build(p, k.seeds, params);
}

// New seeds for the parts that are not locked (`which` names the parts to change, LOCK_* bits).
static void reseed(Seeds& s, u32 which, u32 entropy) {
    if (which & LOCK_NOTES) s.notes = mix(entropy + 0x1111u);
    if (which & LOCK_ACCENTS) s.accents = mix(entropy + 0x2222u);
    if (which & LOCK_GATES) s.gates = mix(entropy + 0x3333u);
    if (which & LOCK_OCTAVES) s.octaves = mix(entropy + 0x4444u);
}

// The seeds a key holds before anything was generated into it.
static void first_seeds(Seeds& s, u32 key) {
    s.notes = s.accents = s.gates = s.octaves = 0;
    reseed(s, 15u, 0xac1d0000u + key * 0x101u);
}

// What a key holds on a new unit: its own pattern, at the first values.
static void first_key(KeyPattern& k, u32 key) {
    first_seeds(k.seeds, key);
    k.type = (u8)LIMITS[TYPE].first; k.density = (u8)LIMITS[DENSITY].first;
    k.length = (u8)LIMITS[LENGTH].first; k.range = (u8)LIMITS[RANGE].first;
}

// The root note: the key held (root 0), or one of C2 to B2 whatever key is held.
static inline i32 root_note(i32 root, i32 held) {
    return root == ROOT_KEY ? held : FIXED_C + clamp(root, 1, 12) - 1;
}

// ------------------------------------------------------------------ the player

// Where notes go: the pack sends them to the instrument, the tests write them into a MIDI file.
struct Out {
    void* user;
    bool (*on)(void* user, u32 note, u32 velocity);
    void (*off)(void* user, u32 note);
};

struct Player {
    u32 running;
    u32 next_at;          // the clock count of the next step's 16th, before swing moves it
    u32 odd;              // the next step is on a second 16th, the ones swing moves
    u32 off_at;           // when the sounding note ends; NEVER while a slide holds it to the next step
    i32 sounding;         // the note sounding, -1 for none
    u32 played;           // steps played since the start
    i32 pos;              // the last position played, 0 to steps-1
    i32 heading;          // the pendulum's way, +1 or -1
    u32 rng;              // jitter and random direction
    u32 bar_steps;        // steps counted toward an automatic generation
    i32 shown;            // the pattern step last played (0 to 63), -1 for none: for the page
    i32 key;              // the key whose pattern plays, -1 before the first step
    i32 root;             // the root note that key plays from
    u32 loop_step;        // steps played since the loop's top: 0 when the next step begins a round
};

static void reset(Player& pl) {
    pl.running = 0; pl.next_at = 0; pl.odd = 0; pl.off_at = NEVER; pl.sounding = -1; pl.played = 0;
    pl.pos = -1; pl.heading = 1; pl.rng = 0x5eed1234u; pl.bar_steps = 0; pl.shown = -1;
    pl.key = -1; pl.root = FIXED_C; pl.loop_step = 0;
}

// Start at the next 16th of the unit's clock: `pulse` is the firmware's own pulse count, 0 to 47.
static void start(Player& pl, u32 now, u32 pulse) {
    u32 p = pulse, half = 0;                              // half: which 16th of the pair it is in
    while (p >= (u32)PULSES_STEP) { p -= PULSES_STEP; half ^= 1u; }
    pl.running = 1;
    pl.odd = p ? half ^ 1u : half;                        // swing keeps to the unit's own 16ths, not the key's
    pl.next_at = now + (p ? (u32)PULSES_STEP - p : 0u);
    pl.played = 0;
    pl.pos = -1;
    pl.heading = 1;
    pl.bar_steps = 0;
    pl.key = -1;
    pl.loop_step = 0;
}

static void silence(Player& pl, const Out& out) {
    if (pl.sounding >= 0) out.off(out.user, (u32)pl.sounding);
    pl.sounding = -1;
    pl.off_at = NEVER;
}

static void stop(Player& pl, const Out& out) {
    silence(pl, out);
    pl.running = 0;
    pl.shown = -1;
}

// The velocities: accent 0 is no contrast (every note 99, so acid rain hears no accent); at 100 the
// accented notes go out at 127 and the others at 44.
static inline u32 velocity(bool accented, i32 accent) {
    if (accent <= 0) return 99u;
    if (accented) return (u32)(100 + hundredth(accent * 27));
    return (u32)(99 - hundredth(accent * 55));
}

// The note of a step: the root key, the transposition, the scale degree and the octave.
static inline i32 pitch(const Step& s, const i32* params, i32 root) {
    i32 n = root + params[TRANSPOSE] + semitones(s.degree, (u32)params[SCALE]) + 12 * (i32)s.octave;
    while (n > 127) n -= 12;
    while (n < 0) n += 12;
    return n;
}

static i32 next_position(Player& pl, const i32* params, i32 length) {
    i32 dir = params[DIRECTION];
    i32 pos = pl.pos;
    if (pl.played == 0 || pos < 0 || pos >= length) {
        pl.heading = 1;
        if (dir == DIR_BACKWARD) return length - 1;
        if (dir == DIR_RANDOM) { pl.rng = mix(pl.rng + 1u); return (i32)below(pl.rng, (u32)length); }
        return 0;
    }
    switch (dir) {
    case DIR_BACKWARD: return pos == 0 ? length - 1 : pos - 1;
    case DIR_PENDULUM:
        if (length == 1) return 0;
        pos += pl.heading;
        if (pos >= length) { pl.heading = -1; pos = length - 2; }
        else if (pos < 0) { pl.heading = 1; pos = 1; }
        return pos;
    case DIR_RANDOM: pl.rng = mix(pl.rng + 1u); return (i32)below(pl.rng, (u32)length);
    default: return pos + 1 >= length ? 0 : pos + 1;
    }
}

// How far swing moves every second 16th, in pulses: late under 50 (12 at 0), early over it (12 at 100).
static inline i32 swing_shift(const i32* params) {
    i32 s = clamp(params[SWING], 0, 100);
    return s <= 50 ? hundredth((50 - s) * 24) : -hundredth((s - 50) * 24);
}

// What a tick may ask of its caller.
enum { WANT_GENERATE = 1 };

// Play one step: end or tie the note before, begin this one. `room` is the pulses until the next step.
static void play_step(Player& pl, const Pattern& pat, const i32* params, i32 root, u32 now, i32 room, const Out& out) {
    i32 length = clamp(pat.length, 1, STEPS);
    i32 pos = next_position(pl, params, length);
    bool rest = false;
    i32 jitter = params[JITTER];
    if (jitter > 0) {
        pl.rng = mix(pl.rng + 0x9e37u);
        if ((i32)below(pl.rng, 200) < jitter) {          // at 100, half the steps stumble
            u32 how = below(mix(pl.rng), 3);
            if (how == 0) rest = true;                    // skip: a rest in its place
            else if (how == 1 && pl.pos >= 0) pos = pl.pos;   // repeat the step before
            else {                                        // jump back one to four steps
                pos -= 1 + (i32)below(mix(pl.rng + 7u), 4);
                while (pos < 0) pos += length;
            }
        }
    }
    pl.pos = pos;
    pl.shown = pos;
    const Step& s = pat.step[pos];
    if (rest || s.gate == GATE_REST) {
        if (pl.sounding >= 0 && pl.off_at == NEVER) silence(pl, out);   // a slide ends at a rest
        return;
    }
    i32 note = pitch(s, params, root);
    u32 vel = velocity(s.accent != 0, params[ACCENT]);
    bool held = pl.sounding >= 0;                         // the note before still sounds: a slide or a long gate
    if (held && pl.sounding == note) {
        if (pl.off_at != NEVER) {                         // the same note again, not tied: struck afresh
            out.off(out.user, (u32)note);
            pl.sounding = -1;
            if (out.on(out.user, (u32)note, vel)) pl.sounding = note;
        }
        // else a tie: the note goes on, no new attack
    } else if (held) {
        i32 old = pl.sounding;                            // the new note first, then the old one ends: legato,
        pl.sounding = -1;                                 // which the acid rain engine plays as a slide
        if (out.on(out.user, (u32)note, vel)) pl.sounding = note;
        out.off(out.user, (u32)old);
    } else {
        if (out.on(out.user, (u32)note, vel)) pl.sounding = note;
    }
    if (s.gate == GATE_SLIDE) {
        pl.off_at = NEVER;
    } else {
        static const u32 BASE[4] = { 0, 6, 12, 20 };      // short, half and long, in pulses of a 24-pulse step
        i32 lasts = hundredth((i32)BASE[s.gate] * params[GATE]);
        lasts = (lasts * room * 2731) >> 16;              // times room / 24: a step swing cuts short keeps its gap
        if (lasts < 1) lasts = 1;
        pl.off_at = now + (u32)lasts;
    }
}

// Another key was asked for: its pattern takes over now, or waits for the loop's top. The line never stops for it.
static void change_key(Player& pl, i32 asked, i32 root, i32 change) {
    if (asked == pl.key) { pl.root = root; return; }      // the same pattern (a MIDI key octaves away): only the root
    if (pl.key >= 0 && change == CHANGE_BAR && pl.loop_step != 0) return;   // not yet: the round is played out
    if (pl.key < 0 || change != CHANGE_STEP) { pl.pos = -1; pl.loop_step = 0; }   // from its first step
    pl.key = asked;                                       // CHANGE_STEP: it joins in at the place the other was at
    pl.root = root;
}

// Once a clock pulse. `now` is the count of pulses, which only goes up. `bank` is the 24 keys' patterns,
// `asked` the key whose pattern should play and `root` the root note for it. Answers WANT_GENERATE four steps
// before the end of each "auto" period, so a new pattern is ready by the bar line (it is for the key `pl.key`).
static u32 tick(Player& pl, const Pattern* bank, i32 asked, const i32* params, i32 root, u32 now, const Out& out) {
    if (!pl.running) return 0;
    if (pl.sounding >= 0 && pl.off_at != NEVER && (i32)(now - pl.off_at) >= 0) silence(pl, out);
    const i32 shift = swing_shift(params);
    if ((i32)(now - pl.next_at) < (pl.odd ? shift : 0)) return 0;
    const i32 room = pl.odd ? PULSES_STEP - shift : PULSES_STEP + shift;
    change_key(pl, clamp(asked, 0, KEYS - 1), root, params[CHANGE]);
    const Pattern& pat = bank[pl.key];
    play_step(pl, pat, params, pl.root, now, room, out);
    if (++pl.loop_step >= (u32)clamp(pat.length, 1, STEPS)) pl.loop_step = 0;
    pl.next_at += PULSES_STEP;                             // the 16ths themselves never move, so turning swing never drifts
    pl.odd ^= 1u;
    ++pl.played;
    u32 want = 0;
    u32 bars = EVERY_BARS[clamp(params[EVERY], 0, 5)];
    if (bars) {
        u32 period = bars * 16u;
        if (++pl.bar_steps >= period) pl.bar_steps = 0;
        if (pl.bar_steps == period - 4u) want |= WANT_GENERATE;
    }
    return want;
}

}  // namespace acidseq

#endif
