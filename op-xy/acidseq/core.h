#pragma once
// Acid seq's patterns: what a key keeps, and how it becomes up to 64 steps. The notes come from
// acidgen.h, the generator the original OP-1's acid seq uses too (and the OP-1 Field's rules), so
// the same types make the same lines; here every key has one seed, and the play page's accent and
// slide amounts move how many steps are accented or slide.
#include <opxy/core/Types.hpp>
#include "acidgen.h"

namespace acidseq {
using opxy::i32;
using opxy::i8;
using opxy::u16;
using opxy::u32;
using opxy::u8;

enum { steps_most = AG_STEPS, types_most = AG_TYPES, view_steps = 16, key_count = 24, scale_count = 12 };
enum Gate { gate_rest = AG_REST, gate_short = AG_SHORT, gate_half = AG_HALF, gate_long = AG_LONG, gate_slide = AG_SLIDE, gate_count };

struct Scale { u8 count; u8 tones[12]; char name[8]; };
static const Scale scales[scale_count] = {
    {7, {0, 2, 3, 5, 7, 8, 10}, "minor"},   {7, {0, 1, 3, 5, 7, 8, 10}, "phrygn"},
    {7, {0, 2, 3, 5, 7, 9, 10}, "dorian"},  {7, {0, 2, 3, 5, 7, 8, 11}, "harm"},
    {5, {0, 3, 5, 7, 10}, "pent-"},         {6, {0, 3, 5, 6, 7, 10}, "blues"},
    {7, {0, 2, 4, 5, 7, 9, 10}, "mixo"},    {7, {0, 2, 4, 5, 7, 9, 11}, "major"},
    {5, {0, 2, 4, 7, 9}, "pent+"},          {7, {0, 2, 4, 6, 7, 9, 11}, "lydian"},
    {7, {0, 1, 3, 5, 6, 8, 10}, "locr"},    {12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, "chrom"},
};

// The octave ranges the "octaves" control picks: the lowest and highest a step may take.
static const i8 range_low[5] = {0, 0, -1, 0, -1}, range_high[5] = {0, 1, 1, 2, 2};
static const char range_names[5][8] = {"0", "0/+1", "-1/+1", "0/+2", "-1/+2"};

struct Step { i8 degree, octave; u8 accent, gate; };
struct Pattern { Step step[steps_most]; u8 length; };

// What one key keeps.
struct Key {
    u32 seed;
    u8 type, density, length, range;   // 1..64, 0..100 %, 1..64, 0..4
};

// A step written in the edit view, which plays instead of the generated one. All keys share one
// list of them, because 24 keys of 64 steps would not fit a player's saved bytes. The step is
// packed: degree + 3 in bits 0..3, octave + 1 in 4..5, gate in 6..8, accent in bit 9.
struct Edit { u8 key, step; u16 word; };
enum { edits_most = 256 };

static inline i32 clamp(i32 v, i32 low, i32 high) { return v < low ? low : v > high ? high : v; }

static inline u32 mix(u32 x) { return ag_mix(x); }
// 0 to n-1 from a random number (n at most 65535).
static inline u32 below(u32 r, u32 n) { return ag_below(r, n); }

// The semitones of a scale degree above the root; degrees outside the scale go down or up octaves.
static inline i32 semitones(i32 degree, u32 scale) {
    const Scale& s = scales[scale < scale_count ? scale : 0];
    i32 count = s.count, octave = 0;
    while (degree < 0) { degree += count; --octave; }
    while (degree >= count) { degree -= count; ++octave; }
    return static_cast<i32>(s.tones[degree]) + 12 * octave;
}

static inline u16 pack(const Step& s) {
    return static_cast<u16>((s.degree + 3) | ((s.octave + 1) << 4) | (s.gate << 6) | ((s.accent ? 1 : 0) << 9));
}
static inline Step unpack(u16 word) {
    Step s;
    s.degree = static_cast<i8>((word & 15) - 3);
    s.octave = static_cast<i8>(clamp(((word >> 4) & 3) - 1, -1, 2));
    s.gate = static_cast<u8>(clamp((word >> 6) & 7, 0, gate_count - 1));
    s.accent = static_cast<u8>((word >> 9) & 1);
    return s;
}

// The generated pattern of a key. `accent` and `slide`, 0..100, are the play page's amounts.
static inline void build(Pattern& p, const Key& key, i32 accent, i32 slide) {
    const i32 type = clamp(key.type, 1, types_most), density = clamp(key.density, 0, 100), range = clamp(key.range, 0, 4);
    const u32 notes = mix(key.seed + AG_SEED_NOTES), accents = mix(key.seed + AG_SEED_ACCENTS);
    const u32 gates = mix(key.seed + AG_SEED_GATES), octaves = mix(key.seed + AG_SEED_OCTAVES);
    i32 degree = 0;
    for (u32 i = 0; i < steps_most; ++i) {
        Step& s = p.step[i];
        degree = ag_degree(notes, i, type, degree);
        s.degree = static_cast<i8>(degree);
        s.octave = static_cast<i8>(ag_octave(octaves, i, type, range_low[range], range_high[range]));
        s.accent = static_cast<u8>(ag_accent(accents, i, type, accent));
        s.gate = static_cast<u8>(ag_gate(gates, i, type, density, slide));
    }
    p.length = static_cast<u8>(clamp(key.length, 1, steps_most));
}

// What a key holds before anything was made in it: its own line, at the first values.
static inline void first_key(Key& key, u32 index) {
    key.seed = 0xac1d0000u + index * 0x101u;
    key.type = 10; key.density = 70; key.length = 16; key.range = 2;
}

// The semitones of a step above the root.
static inline i32 height(const Step& s, u32 scale) { return semitones(s.degree, scale) + 12 * static_cast<i32>(s.octave); }
}
