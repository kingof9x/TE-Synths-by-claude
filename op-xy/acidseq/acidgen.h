/* acidgen.h: the notes of the acid sequencers: which note, octave, accent and gate each step of a line has.
 * Plain C that is also C++, whole numbers only, no division, so the original OP-1 (plugins/acidseq) and the OP-XY
 * (op-xy/acidseq, whose tools/make_panel.py copies this file there) make the same lines. The rules are those of the
 * OP-1 Field's acid seq version 2 (op-1-field/bass-drums-and-sequencer, seq/seq_core.h).
 *
 * A line is fixed by its seed, type and density. The types: 1 to 16 go from a free walk to classic acid; 17 to 64 are
 * six families of eight (pulse, jump, climb, arp, riff, call), each of the eight with a rhythm and a figure length of
 * its own. Density is a percentage: every step has a threshold of its own, so turning it up only adds notes; from type
 * 17 on, 50 % is exactly the type's rhythm.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later (see LICENSE and NOTICE). */
#pragma once

enum { AG_STEPS = 64, AG_TYPES = 64, AG_ACID_MOST = 16 };
enum { AG_REST, AG_SHORT, AG_HALF, AG_LONG, AG_SLIDE };
enum { AG_PULSE, AG_JUMP, AG_CLIMB, AG_ARP, AG_RIFF, AG_CALL };
enum { AG_SEED_NOTES = 0x1111, AG_SEED_ACCENTS = 0x2222, AG_SEED_GATES = 0x3333, AG_SEED_OCTAVES = 0x4444 };

typedef struct { unsigned short rhythm; unsigned char cell, slide, over, half; } ag_kind_t;   /* gates: chances in 100, added up */
static const ag_kind_t ag_kinds[8] = {
    { 0x5555, 4, 8, 28, 70 },     /* x.x.x.x.x.x.x.x.  eighths */
    { 0xcccc, 8, 20, 45, 75 },    /* ..xx..xx..xx..xx  off the beat */
    { 0xdddd, 6, 14, 34, 66 },    /* x.xxx.xxx.xxx.xx  gallop */
    { 0x4949, 3, 26, 60, 84 },    /* x..x..x.x..x..x.  three, three, two */
    { 0x1449, 5, 18, 62, 90 },    /* x..x..x...x.x...  clave */
    { 0xeeee, 7, 10, 24, 50 },    /* .xxx.xxx.xxx.xxx  the beat left out */
    { 0xa529, 8, 46, 72, 90 },    /* x..x.x..x.x..x.x  pushed, and full of slides */
    { 0x4693, 16, 4, 12, 34 },    /* xx..x..x.xx...x.  broken and short */
};
static const char ag_type_names[8][6] = { "free", "acid", "pulse", "jump", "climb", "arp", "riff", "call" };
static inline const char *ag_type_name(int type) { return ag_type_names[((type - 1) >> 3) & 7]; }
static inline const ag_kind_t *ag_kind(int type) { return &ag_kinds[(type - 1) & 7]; }
static inline int ag_family(int type) { return (type - AG_ACID_MOST - 1) >> 3; }
static inline int ag_on_rhythm(const ag_kind_t *k, unsigned i) { return (k->rhythm >> (i & 15u)) & 1; }

static inline int ag_clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
/* a well-mixed 32-bit hash; the random number of a step of a part; 0 to n-1 from one (n at most 65535) */
static inline unsigned ag_mix(unsigned x)
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
static inline unsigned ag_roll(unsigned seed, unsigned step, unsigned salt)
{
    return ag_mix(seed ^ ag_mix(step * 0x9e3779b9u + salt * 0x85ebca6bu + 1u));
}
static inline unsigned ag_below(unsigned r, unsigned n) { return ((r >> 16) * n) >> 16; }
static inline unsigned ag_pick(unsigned seed, unsigned step, unsigned salt, unsigned n) { return ag_below(ag_roll(seed, step, salt), n); }
static inline unsigned ag_within(unsigned i, unsigned cell) { while (i >= cell) i -= cell; return i; }
static inline int ag_acid_step(unsigned seed, unsigned i, int type, unsigned salt) { return ag_pick(seed, i, salt, 16) < (unsigned)type; }
/* a chance in 100 moved by an amount 0..100: 50 leaves it as it is, 100 doubles it */
static inline unsigned ag_scaled(unsigned chance, int amount) { return (chance * (unsigned)amount * 2u * 5243u) >> 19; }

/* A bass line's habits: mostly the root (more on the beat), repeats, then the fifth, the third, the seventh, the
 * fourth, the second and the sixth. r is 0 to 99. */
static inline int ag_acid_degree(unsigned r, unsigned i, int previous)
{
    unsigned root = (i & 3u) == 0 ? 55u : 36u;
    int d = r < root ? 0 : r < root + 14 ? previous : r < root + 26 ? 4 : r < root + 36 ? 2
          : r < root + 44 ? 6 : r < root + 52 ? 3 : r < root + 58 ? 1 : 5;
    return d > 7 || d < 0 ? 0 : d;
}

static inline int ag_family_degree(unsigned seed, unsigned i, int type)
{
    static const signed char colour[4] = { 2, 4, 6, 1 };         /* the notes that are not the root */
    static const signed char chord[4] = { 0, 2, 4, 7 };
    static const signed char moves[4] = { 3, 4, 5, -2 };         /* where a bar's chord may move to */
    const unsigned cell = ag_kind(type)->cell, at = ag_within(i, cell), bar = i >> 4, r = ag_pick(seed, i, 1, 100);
    const int family = ag_family(type);
    if (family == AG_PULSE)                                      /* the root, with a turn at the bar's end */
        return r < ((i & 15u) < 12u ? 90u : 45u) ? 0 : colour[ag_pick(seed, i, 3, 4)];
    if (family == AG_JUMP) return r < 72 ? 0 : r < 90 ? 4 : 6;   /* root and fifth: the octaves do the work */
    if (family == AG_CLIMB) {                                    /* a run up or down the scale, round and round */
        const int falls = ag_pick(seed, bar, 12, 100) < 35;
        return r < 12 ? 0 : ag_clamp((int)(falls ? cell - 1u - at : at), 0, 8);
    }
    if (family == AG_ARP) {                                      /* chord tones; every second bar on another chord */
        const unsigned turn = ag_pick(seed, 0, 12, 4), way = ag_pick(seed, 1, 12, 2);
        const int move = (bar & 1u) ? moves[ag_pick(seed, bar, 13, 4)] : 0;
        return ag_clamp(chord[(way ? turn - at : turn + at) & 3u] + move, -3, 9);
    }
    if (family == AG_RIFF) {                                     /* a short figure repeated, a step changed now and then */
        if (i >= cell && r < 10) return colour[ag_pick(seed, i, 3, 4)];
        return at == 0 ? 0 : ag_acid_degree(ag_pick(seed, at, 14, 100), at | 1u, 4);
    }
    {                                                            /* call: half a bar asked, the other half answers it */
        const unsigned ask = i & 7u;
        const int said = ask == 0 ? 0 : ag_acid_degree(ag_pick(seed, ag_within(ask, cell), 14, 100), ask | 1u, 2);
        if (!(i & 8u)) return said;
        return ag_clamp(said + (int)ag_pick(seed, bar, 15, 6) - 1, -3, 9);
    }
}

/* The scale degree of step i, -3 to 9 (0 the root); `previous` is step i-1's, 0 for the first. */
static inline int ag_degree(unsigned seed, unsigned i, int type, int previous)
{
    unsigned r;
    if (type > AG_ACID_MOST) return ag_family_degree(seed, i, type);
    r = ag_pick(seed, i, 1, 100);
    if (ag_acid_step(seed, i, type, 2)) return ag_acid_degree(r, i, previous);
    /* free: half the time a leap of up to four degrees from the last note, else any degree of the octave */
    return ag_clamp(r < 50 ? previous + (int)ag_pick(seed, i, 3, 9) - 4 : (int)ag_pick(seed, i, 3, 8), -3, 9);
}

/* The octave of step i, within low to high. */
static inline int ag_octave(unsigned seed, unsigned i, int type, int low, int high)
{
    const unsigned r = ag_pick(seed, i, 4, 100);
    int o;
    if (type > AG_ACID_MOST) {
        const int family = ag_family(type);
        const unsigned figure = ag_pick(seed, ag_within(i, ag_kind(type)->cell), 16, 100);
        o = family == AG_PULSE ? r >= 92
          : family == AG_JUMP ? (figure < 45 ? 0 : figure < 85 ? 1 : figure < 93 ? -1 : 2)
          : family == AG_CLIMB ? r >= 94
          : family == AG_ARP ? figure >= 70
          : family == AG_RIFF ? (figure < 66 ? 0 : figure < 90 ? 1 : -1)
          : (i & 8u) && ag_pick(seed, i >> 4, 16, 100) < 50;
    } else if (ag_acid_step(seed, i, type, 5)) o = r < 66 ? 0 : r < 88 ? 1 : r < 96 ? -1 : 2;
    else o = low + (int)ag_pick(seed, i, 6, (unsigned)(high - low + 1));
    return ag_clamp(o, low, high);
}

/* Whether step i is accented. `amount` 0..100: 50 is the type's own number of accents. */
static inline int ag_accent(unsigned seed, unsigned i, int type, int amount)
{
    unsigned r = ag_pick(seed, i, 7, 100), chance;
    if (type > AG_ACID_MOST) {                                   /* the families accent their rhythm, much the same every bar */
        if (i >= 16u && ag_pick(seed, i, 8, 100) < 85) r = ag_pick(seed, i & 15u, 7, 100);
        chance = !ag_on_rhythm(ag_kind(type), i) ? 10u : (i & 3u) ? 42u : 26u;
    } else chance = ag_acid_step(seed, i, type, 8) ? ((i & 1u) ? 36u : 24u) : 25u;       /* acid leans on the off-beats */
    return r < ag_scaled(chance, amount);
}

/* The gate of step i, AG_REST to AG_SLIDE. `density` 0..100 %; `slide` 0..100: 50 is the type's own number of slides. */
static inline int ag_gate(unsigned seed, unsigned i, int type, int density, int slide)
{
    const ag_kind_t *k = ag_kind(type);
    const unsigned r9 = ag_roll(seed, i, 9);
    const unsigned threshold = type <= AG_ACID_MOST ? ag_below(r9, 100) : ag_on_rhythm(k, i) ? ag_below(r9, 50) : 50u + ag_below(r9, 50);
    unsigned r;
    if (i != 0 && threshold >= (unsigned)density) return AG_REST;
    r = ag_pick(seed, i, 10, 100);
    if (type > AG_ACID_MOST) {
        if (r < ag_scaled(k->slide, slide)) return AG_SLIDE;
        r = k->slide + ag_pick(seed, i, 12, 100u - k->slide);
        return r < k->over ? AG_LONG : r < k->half ? AG_HALF : AG_SHORT;
    }
    {
        const int acid = ag_acid_step(seed, i, type, 11);
        if (r < ag_scaled(acid ? 24u : 10u, slide)) return AG_SLIDE;
        r = ag_pick(seed, i, 12, 100);
        return r < (acid ? 34u : 33u) ? AG_LONG : r < (acid ? 68u : 66u) ? AG_HALF : AG_SHORT;
    }
}
