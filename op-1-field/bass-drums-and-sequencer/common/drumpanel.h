// SPDX-License-Identifier: MIT
// What 808 drums and 909 drums share: where their settings live, how the knobs turn them, and their five presets.
//
// The settings are the engine's own "more values" (open-field base 65, docs/more-values.md), not the drum sampler's:
// a kit's own start, end and fade points are its slices, and as decay, tone and snap they made half the drums too
// short or too dull to hear. More values start in the middle, are saved with the sound, and an LFO can move them.
// The key's own pitch, gain and pan still work as the drum sampler has them.
//
// The knobs, with the page up:
//   blue    the drum's own pitch (the drum sampler's knob, not taken here)      shift: one of the five presets
//   ochre   decay of the drum last struck                                       shift: the whole kit's tune
//   grey    tone of the drum last struck
//   red     snap of the last struck drum's kind (all snares, all hats and so on)
// The input function only notes turns; the frame function sets the values, as the base asks.
#pragma once
#include "build_r6e_card.h"
#include "screen.h"
#include "clawd.h"

namespace panel {
typedef unsigned int u32;
typedef unsigned char u8;

enum { KEYS = 24, GROUPS_MOST = 12, PRESETS = 5 };
// The numbers of the more values: never reorder them, a sound keeps its values by number.
enum { PRESET = 0, TUNE = 1, DECAY = 2, TONE = DECAY + KEYS, SNAP = TONE + KEYS };

// A preset: the kit's tune in semitones, then decay, tone and snap (0 to 100) of each kind of drum.
struct Preset {
    char name[12];
    int tune;
    u8 decay[GROUPS_MOST], tone[GROUPS_MOST], snap[GROUPS_MOST];
};

struct Kit {
    const Op1fCard* card;
    const Preset* presets;
    const u8* group;            // each key's kind of drum
    u32 groups;
};

// 2^(n / 12) for n = -12 to 12, Q14: the kit's tune.
static const unsigned short SEMITONE[25] = {8192, 8679, 9195, 9742, 10321, 10935, 11585, 12274, 13004, 13777, 14596, 15464, 16384,
                                            17358, 18390, 19484, 20643, 21870, 23170, 24548, 26008, 27554, 29193, 30929, 32768};

// 0 to 100 as a knob word's top half, 0 to 32,767: 50 is 16,384, the middle.
static inline __attribute__((always_inline)) int level(int percent) {
    const int x = (percent * 20972) >> 6;
    return x < 0 ? 0 : x > 32767 ? 32767 : x;
}
// The pitch step with the kit's tune in it.
static inline __attribute__((always_inline)) u32 tuned(u32 step, int semitones) {
    const int n = semitones < -12 ? 0 : semitones > 12 ? 24 : semitones + 12;
    return ((step >> 14) * SEMITONE[n]);
}

static volatile int turned[2][4];                         // notches so far, written by the input function only
static int used[2][4];                                    // and how many of them the frame function has set
static int part[2][4];                                    // the rest of a notch

// The input function's part: answers 1 when the turn is the panel's.
static inline int input(const Op1fInput* e, u32 how) {
    if (e->what != (u32)OP1F_TURN || !e->mine || !(how & (u32)OP1F_SHOWN_UP) || e->key > 3u) return 0;
    const int shift = e->shift ? 1 : 0;
    if (shift ? e->key > 1u : e->key == 0u) return 0;     // the drum sampler's own
    part[shift][e->key] += e->turn;
    const int notches = part[shift][e->key] >> 10;
    part[shift][e->key] -= notches << 10;
    turned[shift][e->key] = turned[shift][e->key] + notches;
    return 1;
}

static inline int value(const Kit& kit, u32 place, u32 index) {
    int v = 0;
    return op1f_more_get(kit.card, 0, place, index, &v) == 0 ? v : index > (u32)TUNE ? 50 : 0;
}

static inline void add(const Kit& kit, u32 place, u32 index, int by, int low, int high) {
    const int v = value(kit, place, index) + by;
    op1f_more_set(kit.card, 0, place, index, v < low ? low : v > high ? high : v);
}

// Preset `n`, 1 to 5, on the drum sound at `place`.
static inline void load(const Kit& kit, u32 place, int n) {
    const Preset& p = kit.presets[n - 1];
    op1f_more_set(kit.card, 0, place, PRESET, n);
    op1f_more_set(kit.card, 0, place, TUNE, p.tune);
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        op1f_more_set(kit.card, 0, place, DECAY + k, p.decay[kit.group[k]]);
        op1f_more_set(kit.card, 0, place, TONE + k, p.tone[kit.group[k]]);
    }
    for (u32 g = 0; g < kit.groups; ++g) op1f_more_set(kit.card, 0, place, SNAP + g, p.snap[g]);
}

// The frame function's part, once a picture with the page up: `key` is the key last struck plus one, 0 before the first.
static inline void turn(const Kit& kit, u32 place, u32 key) {
    int by[2][4];
    for (int s = 0; s < 2; ++s)
        for (int k = 0; k < 4; ++k) {
            const int now = turned[s][k];
            by[s][k] = now - used[s][k];
            used[s][k] = now;
        }
    if (by[1][0]) {
        const int old = value(kit, place, PRESET);
        int n = old + by[1][0];
        n = n < 1 ? 1 : n > PRESETS ? PRESETS : n;
        if (n != old) load(kit, place, n);
    }
    if (by[1][1]) add(kit, place, TUNE, by[1][1], -12, 12);
    if (!key || key > (u32)KEYS) return;
    if (by[0][1]) add(kit, place, DECAY + key - 1u, by[0][1] * 2, 0, 100);
    if (by[0][2]) add(kit, place, TONE + key - 1u, by[0][2] * 2, 0, 100);
    if (by[0][3]) add(kit, place, SNAP + kit.group[key - 1u], by[0][3] * 2, 0, 100);
}

// The four slots under the page.
static inline void slots(void* canvas, const Kit& kit, u32 place, u32 key, int pitch, bool shift, const char* snap) {
    static const char* const LABELS[4] = {"tune", "decay", "tone", "snap"};
    if (shift) {
        const int n = value(kit, place, PRESET), tune = value(kit, place, TUNE);
        clawd::slot(canvas, 0, "preset", n * 205, n > 0 && n <= PRESETS ? kit.presets[n - 1].name : "turn");
        screen::Text t;
        if (tune > 0) t.put("+");
        t.put(tune);
        clawd::slot(canvas, 1, "kit tune", ((tune + 12) * 2731) >> 6, t.s);
        return;
    }
    for (u32 k = 0; k < 4u; ++k) {
        screen::Text t;
        int fraction = 0;
        if (!key) t.put("-");
        else if (k == 0u) {
            if (pitch > 0) t.put("+");
            t.put(pitch);                                 // semitones, two octaves either way
            fraction = ((pitch + 24) * 1365) >> 6;
        } else {
            const u32 at = k == 1u ? DECAY + key - 1u : k == 2u ? TONE + key - 1u : SNAP + kit.group[key - 1u];
            const int v = value(kit, place, at);
            t.put(v);
            fraction = (v * 2622) >> 8;
        }
        clawd::slot(canvas, k, k == 3u ? snap : LABELS[k], fraction, t.s);
    }
}
}
