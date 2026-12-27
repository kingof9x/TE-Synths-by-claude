#pragma once
// A synthesized drum kit's sound, shared by 808 Drums and 909 Drums (a copy of
// op-xy/tools/drumkit.h in each). Each kit gives it a table of sounds; a key
// plays one of them, with four controls of its own: tune (an octave either way),
// decay (a quarter to four times as long), tone (dark to bright) and snap (the
// noise of snares, claps and toms; the click of kicks).
//
// Four ways of making a sound, integers only, no division:
//   tone   one or two sines with a pitch drop, plus high-passed noise with its
//          own decay: kicks, snares, toms, congas, rim shot, claves, maracas
//   metal  six square oscillators at the 808's cymbal frequencies, high-passed,
//          with noise mixed in: hats, cymbals
//   bell   two squares through a band-pass: the cowbell
//   clap   band-passed noise in three quick bursts and a tail
//
// Ported from our drum kit for the OP-1 (op-1/ in this repository,
// common/drumkit.h): the same steps, at the OP-XY's 44.1 kHz.
// Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later.
#include <opxy/hardware/AudioFormat.hpp>

namespace drumkit {
using opxy::i32;
using opxy::u16;
using opxy::u32;
using opxy::u8;

enum Kind : u8 { tone, metal, bell, clap };
const u8 opens = 0x80;         // in `choke`: the sound a group's other sounds cut short (an open hat)

struct Sound {
    u8 kind;
    u8 choke;                  // 0 none, else a group number, | opens
    u8 piece;                  // which part of the drawn kit it lights (the kit's own numbering)
    u16 f1, f2;                // Hz: the two sines (f2 0: one); metal: the high-pass corner; bell: the squares
    u16 decay_ms;              // the body's time constant with the decay control centred
    u16 decay_step;            // the same as the share lost every 8 samples, Q16: 11889 / decay_ms
    u16 pitch_depth;           // pitch drop: how far above f1 it starts, Q8 (256: an octave up)
    u16 pitch_step;            // the pitch drop's share lost every 8 samples, Q16 (0: no drop)
    u16 noise;                 // noise level, Q15
    u16 noise_step;            // the noise's share lost every 8 samples, Q16 (0: with the body)
    u16 level;                 // Q15
    const char* name;
};

const unsigned owners = 16;    // voices a kit keeps track of, by owner
struct Voice {
    u32 phase[6];
    i32 env, noise_env, pitch_env;   // body, noise and pitch envelopes, Q24
    i32 f0, f1;                      // filter states
    u32 seed;
    u32 age;                         // in steps of 8 samples
    u8 sound, fresh, on, slot;
};
// What every voice of the kit knows about the others: which sound each plays, so a closed hat can cut an open one.
struct Shared {
    u8 sound[owners], on[owners], choked[owners];
};

// 2^(x / 4096) for x in -4096 .. 8192 (an octave down to two up), Q12.
static inline i32 power(i32 x) {
    i32 o = 4096;
    while (x >= 4096) { o <<= 1; x -= 4096; }
    while (x < 0) { o >>= 1; x += 4096; }
    return (o * (4096 + ((x * (2692 + ((x * 1404) >> 12))) >> 12))) >> 12;   // 1 + x (0.657 + 0.343 x)
}
static inline i32 sine(const opxy::i16* table, u32 phase) {
    const u32 index = phase >> 22;
    const i32 fraction = static_cast<i32>(phase >> 7 & 32767);
    return table[index] + ((table[index + 1] - table[index]) * fraction >> 15);
}
// Two steps of a 16-bit shift register a sample, as the OP-1 build's one at twice the rate.
static inline i32 noise(u32& seed) {
    seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);
    seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);
    return static_cast<i32>(seed & 0xFFFFu) - 32768;
}
static inline i32 saturate(i32 x) { return x > 32767 ? 32767 : x < -32767 ? -32767 : x; }
// A one-pole coefficient for half the sample rate it was written for, Q15.
static inline i32 half_rate(i32 a) { return 2 * a - (a * a >> 15); }

// An envelope (Q24) loses `step` (Q16) of itself; the last of it goes in a straight line, so it reaches 0.
static inline i32 fall(i32 env, i32 step) {
    if (!step) return env;
    const i32 loss = ((env >> 12) * step) >> 4;
    env -= loss > 256 ? loss : 256;
    return env < 0 ? 0 : env;
}

const u16 metal_hz[6] = {205, 304, 370, 523, 540, 800};   // the 808's six cymbal oscillators

inline void initialize(Voice& voice, Shared& shared, u32 owner) {
    voice = Voice();
    voice.slot = static_cast<u8>(owner % owners);
    shared.on[voice.slot] = 0;
}
inline void start(Voice& voice, Shared& shared, u32) {
    voice.fresh = 1;
    voice.on = 1;
    shared.on[voice.slot] = 0;       // until its first block says which sound it is
    shared.choked[voice.slot] = 0;
}
inline void destroy(Voice& voice, Shared& shared, u32) {
    voice.on = 0;
    shared.on[voice.slot] = 0;
}
inline bool finished(const Voice& voice) { return !voice.on; }

// One block of `sound` (the voice's key's model). `controls` are the key's tune, decay, tone and snap, Q15.
inline void render(Voice& voice, Shared& shared, const Sound* sounds, u32 count, u32 model,
                   const opxy::i16* sine_table, opxy::Output output, const i32 (&controls)[4]) {
    if (!voice.on) {
        for (unsigned n = 0; n < opxy::block_frames; ++n) output[n] = 0;
        return;
    }
    if (voice.fresh) {                                                // the note's first block: which drum
        voice.fresh = 0;
        voice.sound = static_cast<u8>(model < count ? model : 0);
        for (unsigned i = 0; i < 6; ++i) voice.phase[i] = 0;
        voice.env = voice.noise_env = voice.pitch_env = 1 << 24;
        voice.f0 = voice.f1 = 0;
        voice.age = 0;
        voice.seed = 0xACE1u + voice.slot * 7919u;
        const Sound& struck = sounds[voice.sound];
        if (struck.choke)                                             // a closed hat cuts the open one
            for (unsigned o = 0; o < owners; ++o)
                if (o != voice.slot && shared.on[o] && sounds[shared.sound[o]].choke == ((struck.choke & 0x7F) | opens)) shared.choked[o] = 1;
        shared.sound[voice.slot] = voice.sound;
        shared.on[voice.slot] = 1;
    }
    const Sound& d = sounds[voice.sound];
    const i32 tune = power(((controls[0] - 16384) * 4096) >> 14);    // -12 .. +12 semitones, Q12
    const i32 longer = power(((16384 - controls[1]) * 4096) >> 13);  // decay rate x 4 .. x 0.25, Q12
    const i32 bright = controls[2], snap = controls[3];
    const i32 gain = d.level;
    i32 kd = d.decay_step * longer >> 12, kn = d.noise_step * longer >> 12;
    const i32 kp = d.pitch_step;
    if (shared.choked[voice.slot]) kd = kn = 4000;                    // closed: gone in a few ms
    if (kd > 30000) kd = 30000;
    if (kn > 30000) kn = 30000;
    // 2^32 / 44100 = 97392: Hz to a phase step, through the tune's Q12.
    const u32 i1 = (static_cast<u32>(d.f1) * 97392u >> 12) * static_cast<u32>(tune), i2 = (static_cast<u32>(d.f2) * 97392u >> 12) * static_cast<u32>(tune);
    u32 im[6] = {};
    if (d.kind == metal)
        for (unsigned i = 0; i < 6; ++i) im[i] = (static_cast<u32>(metal_hz[i]) * 2u * 97392u >> 12) * static_cast<u32>(tune);
    i32 env24 = voice.env, nenv24 = voice.noise_env, penv24 = voice.pitch_env, f0 = voice.f0, f1 = voice.f1, env = 0, nenv = 0;
    u32 seed = voice.seed;
    const i32 nlev = d.kind == metal ? d.noise : (d.noise * (8192 + (snap * 3 >> 2))) >> 15;   // snap: x 0.25 .. x 1
    // Filters: the noise high-pass of a tone and the band of the clap follow tone; the metal's corner is f1.
    i32 corner = d.kind == metal ? 2000 + static_cast<i32>(d.f1) * 2 + (bright >> 2) : 1500 + (bright >> 1);
    corner = half_rate(corner > 32767 ? 32767 : corner);              // one-pole, Q15
    const i32 band = d.kind == bell ? 6200 : 3600 + (bright >> 3);    // state-variable f, Q15 (about 2 sin(pi f / fs))

    for (unsigned j = 0; j < opxy::block_frames / 8; ++j) {
        const bool bursting = d.kind == clap && voice.age < 165;
        if (bursting && (voice.age == 55 || voice.age == 110)) nenv24 = 1 << 24;   // bursts at 10 and 20 ms
        if (voice.age < 65535) ++voice.age;
        env24 = fall(env24, kd);
        nenv24 = fall(nenv24, bursting ? 2600 : kn);
        penv24 = fall(penv24, kp);
        env = env24 >> 9;
        nenv = nenv24 >> 9;
        const i32 penv = penv24 >> 9;
        const u32 bend = static_cast<u32>(4096 + ((static_cast<i32>(d.pitch_depth) * penv) >> 11));   // pitch multiplier, Q12
        const u32 d1 = (i1 >> 12) * bend, d2 = (i2 >> 12) * bend;
        const i32 nl = (nlev * nenv) >> 15;
        i32* const o = output + j * 8;
        switch (d.kind) {
        case tone:
            for (unsigned i = 0; i < 8; ++i) {
                voice.phase[0] += d1;
                i32 x = sine(sine_table, voice.phase[0]);
                if (d2) { voice.phase[1] += d2; x = (x + (sine(sine_table, voice.phase[1]) >> 1)) * 21845 >> 15; }
                x = (x * env) >> 15;
                if (nl > 16) {
                    const i32 nz = noise(seed);
                    f0 += ((nz - f0) * corner) >> 15;                 // low-pass; the noise used is what is above it
                    x += ((nz - f0) * nl) >> 15;
                }
                x = saturate(x);
                x -= (((((x * x) >> 15) * x) >> 15) * 10923) >> 15;
                o[i] = saturate(((x + (x >> 1)) * gain) >> 15) * 32768;
            }
            break;
        case metal:
            for (unsigned i = 0; i < 8; ++i) {
                i32 x = 0;
                for (unsigned q = 0; q < 6; ++q) { voice.phase[q] += im[q]; x += static_cast<i32>(voice.phase[q] >> 31) * 2 - 1; }
                x *= 5000;
                if (nl > 16) x += (noise(seed) * nl) >> 15;
                f0 += ((x - f0) * corner) >> 15;                      // two high-pass poles
                i32 h = x - f0;
                f1 += ((h - f1) * corner) >> 15;
                h -= f1;
                o[i] = saturate(((((saturate(h) * env) >> 15) * gain) >> 15) * 3) * 32768;   // x 3: see the kit's README
            }
            break;
        case bell:
            for (unsigned i = 0; i < 8; ++i) {
                voice.phase[0] += d1;
                voice.phase[1] += d2;
                const i32 x = (static_cast<i32>(voice.phase[0] >> 31) + static_cast<i32>(voice.phase[1] >> 31) - 1) * 9000;
                f0 += (f1 * band) >> 15;                              // band-pass: f1 is the band, f0 the low
                f1 += ((x - f0 - (f1 >> 1)) * band) >> 15;
                o[i] = saturate((((saturate(f1) * env) >> 15) * gain) >> 14) * 32768;
            }
            break;
        default:                                                      // clap
            for (unsigned i = 0; i < 8; ++i) {
                const i32 x = noise(seed) >> 1;
                f0 += (f1 * band) >> 15;
                f1 += ((x - f0 - (f1 >> 1)) * band) >> 15;
                const i32 e = bursting ? nenv : env;
                o[i] = saturate((((saturate(f1) * e) >> 15) * gain) >> 14) * 32768;
            }
        }
    }
    voice.env = env24; voice.noise_env = nenv24; voice.pitch_env = penv24;
    voice.f0 = f0; voice.f1 = f1; voice.seed = seed;
    const i32 nl = d.kind == tone ? (nlev * nenv) >> 15 : 0;
    if (env < 40 && nl < 40 && voice.age > 200) {                     // rung out: silent until the next note
        voice.on = 0;
        shared.on[voice.slot] = 0;
    }
}
}
