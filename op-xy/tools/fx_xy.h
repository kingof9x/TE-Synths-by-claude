#pragma once
// Shared by the tempo effects sync delay, tape echo and spew (a copy of
// op-xy/tools/fx_xy.h): the send bus in and out of fxcore.h's 16-bit sound code,
// the tempo, and the few words each effect sends its page.
#include <opxy/effect/Effect.hpp>
#include <opxy/ui/AudioSnapshot.hpp>
#include "fxcore.h"

namespace fxxy {
using opxy::i32;
using opxy::u32;

// What an effect tells its page, once a block (definition.json: audioWords 4).
enum Word : u32 { word_tick = 0, word_count = 1, word_value = 2, word_level = 3, word_total = 4 };

// Frames in a 96th of a quarter note, times 256: 44100 * 60 * 256 / 96 / bpm.
// One division a block, as the SDK's own ping-pong delay does.
static inline unsigned tick_q8(u32 bpm_x10) { return 70560000u / (bpm_x10 >= 200u && bpm_x10 <= 9999u ? bpm_x10 : 1200u); }

// A control word as 0 .. 32767.
static inline int knob(i32 word) { return word < 0 ? 0 : word >> 16; }

// The stock note lengths (1/32, 1/32., 1/16, 1/16., 1/8, 1/8., 1/4, 1/2) in 96ths of a quarter note.
static inline unsigned length_ticks(i32 word) { return opxy::division_sixteenths[opxy::division(word)] * 6u; }

// The send bus (raised by definition.json's busShift) to 16 bits and back. Toward
// zero, so a whisper below one step is silence and not a steady -1.
static inline void take(opxy::Channel left, opxy::Channel right, int* a, int* b) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        a[i] = (left[i] + ((left[i] >> 31) & 0xffff)) >> 16;
        b[i] = (right[i] + ((right[i] >> 31) & 0xffff)) >> 16;
    }
}
static inline void give(const int* a, const int* b, opxy::Channel left, opxy::Channel right) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        left[i] = fxc_sat(a[i]) * 65536;
        right[i] = fxc_sat(b[i]) * 65536;
    }
}
static inline void silence(opxy::Channel left, opxy::Channel right) {
    for (unsigned i = 0; i < opxy::block_frames; ++i) left[i] = right[i] = 0;
}

// Listens to what comes in: a level that falls away over about 0.2 s, and a count
// of the hits (a sound starting, or jumping to twice the level) for the page.
struct Ear {
    i32 level;      // 0 .. 32767
    i32 peak;       // the last block's loudest sample
    u32 hits;
    u32 wait;       // blocks before the next hit may count
};
static inline void hear(Ear& ear, const int* a, const int* b) {
    int peak = 0;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const int x = a[i] < 0 ? -a[i] : a[i], y = b[i] < 0 ? -b[i] : b[i];
        if (x > peak) peak = x;
        if (y > peak) peak = y;
    }
    ear.peak = peak;
    if (ear.wait) --ear.wait;
    if (peak > 96 && peak > 2 * ear.level && !ear.wait) { ++ear.hits; ear.wait = 41; }   // at most one every 60 ms
    ear.level = peak > ear.level ? peak : ear.level - (ear.level >> 7) - (ear.level > 0);
    if (ear.level < 0) ear.level = 0;
}

static inline void tell(const opxy::AudioContext& audio, u32 tick, u32 count, u32 value, u32 level) {
    audio.publish_word(word_tick, tick);
    audio.publish_word(word_count, count);
    audio.publish_word(word_value, value);
    audio.publish_word(word_level, level);
}
}
