// SPDX-License-Identifier: MIT
// Copyright (c) 2026 kingof9x
//
// 808 drums: a drum engine that sounds (open-field base 63, docs/drum-engine.md, "A drum engine that sounds"),
// written from scratch. Every sound is synthesized from simple models of a classic analog drum machine's circuits:
// no samples, no firmware material. It names no address of the unit's and changes no place of the firmware.
//
// What the owner meets: `808 drums` in the drum's engine list (shift and T1 on a drum sound playing the drum
// sampler). Each of the 24 keys plays one sound (DEFS below). Each key's own settings are reused:
//   pitch -> tune, start -> decay, end -> tone, fade -> snappy (snare, clap) or attack (the rest), gain and pan as
//   the drum sampler uses them. Velocity sets the accent (louder). The middle of each knob is the classic sound.
// A closed hat (or the pedal hat) chokes an open hat on the same drum sound, like the original; the unit's own
// choke group (play mode "group") also cuts any voice.
//
// How it plays. `render` runs once a block (128 frames at 88,200 Hz) for each sounding voice, on the audio thread.
// It works in whole numbers only: no float, no 64-bit multiply, no division, no call (every helper is forced
// inline), a few dozen bytes of stack. Envelopes are worked out once every 8 frames (an exact exponential fall by a
// mantissa and a shift) and ramped linearly between. The voice's sound is made in mono into the back half of `out`,
// then spread to left and right in place with the key's gain, pan and the velocity.
//
// The page: the base's blank page stands in for T1, and the frame function paints Clawd at a drum kit that lights where
// it is struck, with the struck key's sound name and its tune, decay, tone and snappy/attack as the key holds them. The four knobs pass through to the drum sampler's
// own page, so they still set the key's pitch, start, end and fade, which this engine reads.

#include "build_r6e_card.h"
#include "clawd.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#define INLINE static inline __attribute__((always_inline))

extern "C" const Op1fCard op1f_card_clawd_808_drums OP1F_NAMED("op1f_card_clawd_808_drums");

enum { FRAMES = 128, CHUNK = 8, CHUNKS = FRAMES / CHUNK, KEYS = 24, SLOTS = 8, ASK = 0 };
enum { BLOCK_BYTES = 56, FRAME_LEVEL_4 = 40 };
enum { KICK, SNARE, CLAP, TOM, RIM, CLAVE, MARACA, COWBELL, HAT };
enum { ATTACK = 0, SNAPPY = 1 };                               // what the key's fade knob does
enum { CHOKES = 1, CHOKED = 2, FOLLOW2 = 4 };                  // FOLLOW2: the second envelope follows the decay knob
enum { FULL = 0x7fff0000, QUIET = 0x7fff0000 >> 12 };          // an envelope's top, and about -72 dB under it
enum { CLICK_FALL = 2, CUT_FALL = 0x16081 };                   // a click's fall (index), a cut's fall (~3 ms to -60 dB)
enum { BURSTS = 4 };

// A phase step a frame at 88,200 frames a second, a whole cycle 2^32; and a filter word, 2 pi f / 88,200 in Q15.
// Both are folded by the compiler: no float at run time.
#define STEP(hz) ((u32)((hz) * 4294967296.0 / 88200.0 + 0.5))
#define FQ(hz) ((u16)((hz) * 6.283185307179586 / 88200.0 * 32768.0 + 0.5))

// An envelope's fall every 8 frames, for 64 times to fall by 60 dB from 5 ms to 10 s (each 1.128 times the last):
// the fall is e * m / 2^(16 + s), m the low 16 bits (16,384 to 32,767), s the bits above. Worked out on a computer.
static const u32 FALLS[64] = {
    0x2789b, 0x26ba5, 0x26001, 0x25590, 0x24c36, 0x243d8, 0x378ba, 0x36b60, 0x35f75, 0x354d6, 0x34b60, 0x342f3,
    0x476e8, 0x46991, 0x45db5, 0x4532a, 0x449cc, 0x4417b, 0x5742e, 0x5670f, 0x55b69, 0x55113, 0x547e6, 0x67f85,
    0x67113, 0x66443, 0x658e6, 0x64ed2, 0x645e1, 0x77be8, 0x76dd9, 0x76162, 0x75654, 0x74c87, 0x743d7, 0x87846,
    0x86a9d, 0x85e81, 0x853c5, 0x84a41, 0x841d2, 0x974af, 0x9676e, 0x95bad, 0x95143, 0x94807, 0xa7fb0, 0xa712e,
    0xa6451, 0xa58eb, 0xa4ed0, 0xa45db, 0xb7bd6, 0xb6dc3, 0xb614a, 0xb563c, 0xb4c6f, 0xb43bf, 0xc7818, 0xc6a72,
    0xc5e59, 0xc53a0, 0xc4a1f, 0xc41b2};

// 2^(i/16) for i = -32 to 32 in Q14: two octaves down to two up, for the tone knob.
static const u32 EXP2[65] = {
    4096, 4277, 4467, 4664, 4871, 5087, 5312, 5547, 5793, 6049, 6317, 6597, 6889, 7194, 7512, 7845, 8192, 8555, 8933,
    9329, 9742, 10173, 10624, 11094, 11585, 12098, 12634, 13193, 13777, 14387, 15024, 15689, 16384, 17109, 17867,
    18658, 19484, 20347, 21247, 22188, 23170, 24196, 25268, 26386, 27554, 28774, 30048, 31379, 32768, 34219, 35734,
    37316, 38968, 40693, 42495, 44376, 46341, 48393, 50535, 52773, 55109, 57549, 60097, 62757, 65536};

// The six square oscillators of the hats and cymbal (the classic circuit's six, roughly in tune with it).
static const u32 HAT_STEPS[6] = {STEP(205.3), STEP(304.4), STEP(369.6), STEP(522.7), STEP(540.0), STEP(800.0)};

// Clap: where the bursts begin, in frames from the strike (about 11, 23 and 35 ms; on 8-frame boundaries).
static const u32 BURST_AT[BURSTS] = {0, 1000, 2000, 3104};

// One key's sound. `decay` and `decay2` index FALLS; `level` is a make-up gain in Q12. The rest by type:
//   KICK, TOM   step[0] the pitch; a: how far the pitch starts above it (Q12); b: TOM's noise
//   SNARE, RIM  step[0], step[1] the two tones; fc: SNARE's noise highpass; a: the upper tone's share (Q15);
//               b: SNARE's snappy (noise level)
//   CLAP        fc, q: the bandpass; b: the tail's level (a: set at the strike, the noise's level for the tone)
//   CLAVE       step[0], step[1]: the ping and a woody partial; a: the partial's level
//   MARACA      fc, q: the bandpass
//   COWBELL     step[0], step[1] the two squares; fc, q: the bandpass; a: the share of the fast first stage
//   HAT         fc, q: the bandpass; hc: the highpass after it; b: the sizzle of the strike
struct Def {
    char name[14];
    u8 type, role, flags, decay, decay2, pad;
    u16 level, fc, hc, q, a, b;
    u32 step[2];
};

static const Def DEFS[KEYS] = {
    {"kick long",    KICK,    ATTACK, 0,       47, 12, 0, 4096, 0, 0, 0, 2048, 6000, {STEP(47), 0}},
    {"kick",         KICK,    ATTACK, 0,       40, 12, 0, 4096, 0, 0, 0, 2458, 8000, {STEP(52), 0}},
    {"kick short",   KICK,    ATTACK, 0,       31, 10, 0, 4096, 0, 0, 0, 2458, 8000, {STEP(56), 0}},
    {"kick punch",   KICK,    ATTACK, 0,       35,  9, 0, 4096, 0, 0, 0, 4915, 14000, {STEP(62), 0}},
    {"snare",        SNARE,   SNAPPY, FOLLOW2, 28, 21, 0, 3610, FQ(1500), 0, 0, 12000, 16000, {STEP(180), STEP(330)}},
    {"snare low",    SNARE,   SNAPPY, FOLLOW2, 31, 24, 0, 3600, FQ(900), 0, 0, 11000, 13000, {STEP(150), STEP(275)}},
    {"snare snap",   SNARE,   SNAPPY, FOLLOW2, 27, 18, 0, 3610, FQ(3000), 0, 0, 13000, 22000, {STEP(220), STEP(400)}},
    {"rimshot",      RIM,     ATTACK, 0,        9,  0, 0, 4096, 0, 0, 0, 13000, 6000, {STEP(455), STEP(1667)}},
    {"clap",         CLAP,    SNAPPY, 0,       30,  4, 0, 17000, FQ(1100), 0, 15000, 0, 12000, {0, 0}},
    {"clap dry",     CLAP,    SNAPPY, 0,       20,  4, 0, 15000, FQ(1300), 0, 15000, 0, 6000, {0, 0}},
    {"claves",       CLAVE,   ATTACK, 0,       13,  0, 0, 4096, 0, 0, 0, 6000, 3000, {STEP(2500), STEP(6750)}},
    {"maracas",      MARACA,  ATTACK, 0,       18,  0, 0, 5600, FQ(7000), 0, 26000, 0, 0, {0, 0}},
    {"tom low",      TOM,     ATTACK, 0,       37, 14, 0, 4096, 0, 0, 0, 1229, 5000, {STEP(95), 0}},
    {"tom mid",      TOM,     ATTACK, 0,       35, 14, 0, 4096, 0, 0, 0, 1229, 5000, {STEP(135), 0}},
    {"tom high",     TOM,     ATTACK, 0,       33, 14, 0, 4096, 0, 0, 0, 1229, 5000, {STEP(185), 0}},
    {"conga low",    TOM,     ATTACK, 0,       29, 10, 0, 4096, 0, 0, 0, 600, 0, {STEP(210), 0}},
    {"conga mid",    TOM,     ATTACK, 0,       27, 10, 0, 4096, 0, 0, 0, 600, 0, {STEP(300), 0}},
    {"conga high",   TOM,     ATTACK, 0,       25, 10, 0, 4096, 0, 0, 0, 600, 0, {STEP(420), 0}},
    {"cowbell",      COWBELL, ATTACK, FOLLOW2, 34, 11, 0, 16400, FQ(900), 0, 20000, 22000, 0, {STEP(540), STEP(800)}},
    {"closed hat",   HAT,     ATTACK, CHOKES,  17,  0, 0, 28600, FQ(7500), FQ(6000), 22000, 0, 4000, {0, 0}},
    {"pedal hat",    HAT,     ATTACK, CHOKES,  22,  0, 0, 27200, FQ(7000), FQ(5500), 22000, 0, 4000, {0, 0}},
    {"open hat",     HAT,     ATTACK, CHOKED,  37,  0, 0, 32000, FQ(7500), FQ(6000), 22000, 0, 4000, {0, 0}},
    {"cymbal",       HAT,     ATTACK, 0,       45,  0, 0, 18500, FQ(4500), FQ(2500), 26000, 0, 3000, {0, 0}},
    {"cymbal short", HAT,     ATTACK, 0,       36,  0, 0, 24200, FQ(5500), FQ(3000), 26000, 0, 3000, {0, 0}},
};

// A voice's memory, laid out by the pack (the recipe's voice_bytes).
struct Voice {
    u32 on, cut, key, type, t, burst, choke, seen;
    int A, E2, E3;                      // the envelopes, Q31: the main one, a second (pitch, tone, burst, attack), a click
    u32 fA, f2, f3;                     // their falls (FALLS words)
    u32 ph[6];                          // oscillator phases
    int lo, bd, lp, nz;                 // filter states: the bandpass's low and band, a one-pole's, the noise's lowpass
    u32 seed;
    int fq, hq, qd, a, b, click;        // filter words and the sound's own amounts, set at the strike
    u32 amp;                            // the accent: 0.3 to 1.0 of full, Q15
};
enum { VOICE_BYTES = 128 };
static_assert(sizeof(Voice) <= VOICE_BYTES, "the memory the recipe declares a voice");

// Shared between voices (they render one after another, never at once) and with the frame function (single words).
static volatile u32 chokes[SLOTS];                // closed hats struck on each drum sound
static volatile u32 struck[SLOTS];                // the key last struck on each drum sound, plus 1 (0: none yet)
static volatile int heard[SLOTS][4];              // that key's pitch, start, end and fade words as it last played
// The last strikes on each drum sound, for the page: how many there were, and the last eight's keys.
static volatile u32 strike_count[SLOTS];
static volatile u8 strike_key[SLOTS][8];
static u32 strikes;                               // counts strikes, to vary the noise from one to the next

INLINE int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

// A sine of the phase (a whole cycle 2^32): a parabola, then bent nearer a sine (error about 0.1 %), about +-32,768.
INLINE int sine(u32 phase) {
    int x = (int)phase >> 16;
    int ax = x < 0 ? -x : x;
    int y = (x * (32768 - ax)) >> 13;
    int ay = y < 0 ? -y : y;
    return y + (((((y * ay) >> 15) - y) * 7373) >> 15);
}

// The parabola alone (a few percent of overtones): enough under noise or for a short ping, and cheaper.
INLINE int rough_sine(u32 phase) {
    int x = (int)phase >> 16;
    int ax = x < 0 ? -x : x;
    return (x * (32768 - ax)) >> 13;
}

// An envelope's fall over 8 frames: e less e * m / 2^(16 + s).
INLINE int fall(int e, u32 f) { return e - (int)((((u32)e >> 16) * (f & 0xffffu)) >> (f >> 16)); }

INLINE u32 next_noise(u32 s) { return s * 1664525u + 1013904223u; }

INLINE void begin(Voice* v, const Op1fDrumVoiceBlock* now, u32 slot) {
    u32 key = now->key < (u32)KEYS ? now->key : (u32)KEYS - 1u;
    const Def* d = &DEFS[key];
    const int* val = now->values;
    int decay = 16384, tone = 16384, fade = 16384;          // the knobs' middles: the classic sound
    if (val) {
        decay = clampi(val[1] >> 16, 0, 32767);
        tone = clampi(val[2] >> 16, 0, 32767);
        fade = clampi(val[6] >> 16, 0, 32767);
    }
    int shift = (decay - 16384) >> 10;                      // -16 to 15 steps of FALLS: 0.15 to 6.5 times as long
    int bright = EXP2[((tone - 16384) >> 9) + 32];          // 0.25 to 4 times, Q14
    int extra = fade;                                        // 0 to 2 times, Q14

    v->on = 1;
    v->cut = 0;
    v->key = key;
    v->type = d->type;
    v->t = 0;
    v->burst = 1;
    v->A = v->E2 = v->E3 = FULL;
    v->fA = FALLS[clampi(d->decay + shift, 0, 63)];
    v->f2 = FALLS[clampi(d->decay2 + ((d->flags & FOLLOW2) ? shift : 0), 0, 63)];
    v->f3 = FALLS[CLICK_FALL];
    v->lo = v->bd = v->lp = v->nz = 0;
    u32 s = 0x9e3779b9u ^ (key * 0x85ebca6bu) ^ (++strikes * 0x27d4eb2fu);
    v->seed = s;
    for (u32 i = 0; i < 6u; ++i) {                          // the hats' oscillators run free: start them anywhere
        s = next_noise(s);
        v->ph[i] = d->type == HAT ? s : 0u;
    }
    v->fq = clampi((d->fc * bright) >> 14, 64, 24000);
    v->hq = clampi((d->hc * bright) >> 14, 64, 24000);
    v->qd = d->q;
    v->a = d->a;
    v->b = d->b;
    v->click = 0;
    switch (d->type) {
    case KICK:
        v->a = clampi((d->a * bright) >> 14, 0, 8191);      // how far the pitch falls
        v->click = (d->b * extra) >> 14;
        break;
    case TOM:
        v->a = clampi((d->a * bright) >> 14, 0, 8191);
        v->click = (5000 * extra) >> 14;
        break;
    case SNARE:
        v->b = (d->b * extra) >> 14;                        // snappy
        break;
    case CLAP:
        v->b = (d->b * extra) >> 14;                        // the tail
        v->a = tone > 16384 ? EXP2[32 - ((tone - 16384) >> 10)] : 16384;   // a wider band passes more noise
        break;
    case RIM:
        v->a = clampi(d->a + ((tone - 16384) >> 1), 0, 32767);
        v->click = (d->b * extra) >> 14;
        break;
    case CLAVE:
        v->a = clampi((d->a * bright) >> 14, 0, 32767);
        v->click = (d->b * extra) >> 14;
        break;
    case MARACA:
        v->f2 = FALLS[fade >> 11];                          // the attack: 0 (instant) to 15 (slow)
        break;
    case COWBELL:
        v->a = clampi((d->a * extra) >> 14, 0, 32767);
        break;
    case HAT:
        v->click = (d->b * extra) >> 14;
        break;
    }
    int vel = now->velocity >> 16;                          // 0 to 32,512; 0 or less: velocity off, full
    if (vel <= 0 || vel > 32767) vel = 32767;
    v->amp = 9830u + (u32)((vel * 22937) >> 15);
    if (d->flags & CHOKES) chokes[slot] = chokes[slot] + 1u;
    v->choke = (d->flags & CHOKED) ? 1u : 0u;
    v->seen = chokes[slot];
    struck[slot] = key + 1u;
    strike_key[slot][strike_count[slot] & 7u] = (u8)key;
    strike_count[slot] = strike_count[slot] + 1u;
}

extern "C" unsigned drums808_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("drums808_render");
extern "C" unsigned drums808_render(const Op1fDrumVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (v == 0 || now->bytes < (u32)BLOCK_BYTES) {
        for (u32 k = 0; k < 2u * FRAMES; ++k) out[k] = 0;
        return 0;
    }
    u32 slot = now->slot & (SLOTS - 1u);
    u32 events = now->events;
    if (events & (u32)OP1F_VOICE_FRESH) v->on = 0;          // handed over: silent until a note begins
    if (events & (u32)OP1F_VOICE_BEGINS) begin(v, now, slot);
    if (!v->on) {
        for (u32 k = 0; k < 2u * FRAMES; ++k) out[k] = 0;
        return 0;
    }
    if (events & (u32)OP1F_VOICE_CUT) v->cut = 1;           // the unit's choke group, or the voice taken
    if (v->choke && chokes[slot] != v->seen) v->cut = 1;    // an open hat, choked by a closed hat
    if (v->cut) {
        v->fA = v->f2 = v->f3 = CUT_FALL;
        v->burst = BURSTS;
    }
    const int* val = now->values;
    if (val && struck[slot] == v->key + 1u) {               // what the page shows: the key as it plays now
        heard[slot][0] = val[0];
        heard[slot][1] = val[1];
        heard[slot][2] = val[2];
        heard[slot][3] = val[6];
    }

    // The tune: the unit's step for the key's pitch and the sound's octave, 2^27 as it is, held to two octaves.
    u32 tune = now->step ? now->step : 1u << 27;
    if (tune < (1u << 25)) tune = 1u << 25;
    if (tune > (1u << 29)) tune = 1u << 29;
    u32 tn = tune >> 19;                                    // 64 to 1,024; 256 as it is
    const Def* d = &DEFS[v->key];
    u32 s0 = (d->step[0] >> 8) * tn, s1 = (d->step[1] >> 8) * tn;
    int bend = (int)(s0 >> 12);

    int A = v->A, E2 = v->E2, E3 = v->E3;
    u32 fA = v->fA, f2 = v->f2, f3 = v->f3;
    u32 p0 = v->ph[0], p1 = v->ph[1];
    int lo = v->lo, bd = v->bd, lp = v->lp, nz = v->nz;
    u32 seed = v->seed;
    int fq = v->fq, hq = v->hq, qd = v->qd, a = v->a, b = v->b, click = v->click;
    u32 type = v->type, t = v->t;
    int* m = out + FRAMES;                                  // the mono sound, in the back half of `out`

    for (u32 c = 0; c < (u32)CHUNKS; ++c, m += CHUNK, t += CHUNK) {
        if (type == CLAP && v->burst < (u32)BURSTS && t >= BURST_AT[v->burst]) {
            E2 = FULL;                                      // the next burst of the clap
            v->burst++;
        }
        int nA = fall(A, fA), n2 = fall(E2, f2), n3 = fall(E3, f3);
        int dA = (nA - A) >> 3, d2 = (n2 - E2) >> 3, d3 = (n3 - E3) >> 3;
        int ea = A, e2 = E2, e3 = E3;
        switch (type) {
        case KICK:                                          // a falling sine, a bend at the start, a click
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int s = sine(p0);
                p0 += s0 + (u32)(bend * ((a * (e2 >> 16)) >> 15));
                int y = (s * (ea >> 16)) >> 16;
                seed = next_noise(seed);
                lp += ((((int)seed >> 16) - lp) * 8000) >> 15;
                y += (lp * ((click * (e3 >> 16)) >> 15)) >> 15;
                m[k] = y;
                ea += dA; e2 += d2; e3 += d3;
            }
            break;
        case TOM:                                           // the kick's circuit, higher, with a little noise
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int s = sine(p0);
                p0 += s0 + (u32)(bend * ((a * (e2 >> 16)) >> 15));
                int aq = ea >> 16;
                int y = (s * aq) >> 16;
                seed = next_noise(seed);
                int n = (int)seed >> 16;
                lp += ((n - lp) * 2000) >> 15;
                y += (lp * ((aq * b) >> 15)) >> 15;
                y += (n * ((click * (e3 >> 16)) >> 15)) >> 17;
                m[k] = y;
                ea += dA; e2 += d2; e3 += d3;
            }
            break;
        case SNARE:                                         // two tones under highpassed noise
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int s = (rough_sine(p0) * (32767 - a) + rough_sine(p1) * a) >> 15;
                p0 += s0; p1 += s1;
                int y = (s * (e2 >> 16)) >> 16;
                seed = next_noise(seed);
                nz += (((int)seed >> 16) - nz) >> 1;        // the noise, lowpassed near 10 kHz (no multiply)
                lp += ((nz - lp) * fq) >> 15;
                int h = (nz - lp) >> 1;
                y += (((h * (ea >> 16)) >> 15) * b) >> 15;
                m[k] = y;
                ea += dA; e2 += d2;
            }
            break;
        case RIM:                                           // two short pings and a tick
        case CLAVE: {
            int w0 = type == CLAVE ? 26000 : 32767 - a;
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int s = (rough_sine(p0) * w0 + rough_sine(p1) * a) >> 15;
                p0 += s0; p1 += s1;
                int y = (s * (ea >> 16)) >> 16;
                seed = next_noise(seed);
                y += (((int)seed >> 16) * ((click * (e3 >> 16)) >> 15)) >> 17;
                m[k] = y;
                ea += dA; e3 += d3;
            }
            break;
        }
        case CLAP:                                          // bursts of bandpassed noise, then a tail
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                seed = next_noise(seed);
                int n = (((int)seed >> 17) * a) >> 14;
                lo += (fq * (bd >> 2)) >> 13;
                int hi = n - lo - ((qd * (bd >> 2)) >> 13);
                bd += (fq * (hi >> 2)) >> 13;
                int g = (e2 >> 16) + (((ea >> 16) * b) >> 15);
                m[k] = (bd * g) >> 16;
                ea += dA; e2 += d2;
            }
            break;
        case MARACA:                                        // high noise (a wide bandpass), a soft attack, a short fall
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                seed = next_noise(seed);
                int n = (int)seed >> 17;
                lo += (fq * (bd >> 2)) >> 13;
                int hi = n - lo - ((qd * (bd >> 2)) >> 13);
                bd += (fq * (hi >> 2)) >> 13;
                int g = ((ea >> 16) * (32767 - (e2 >> 16))) >> 15;
                m[k] = (bd * g) >> 15;
                ea += dA; e2 += d2;
            }
            break;
        case COWBELL:                                       // two squares through a bandpass, two stages of fall
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int x = (int)((p0 >> 31) + (p1 >> 31)) * 8192 - 8192;
                p0 += s0; p1 += s1;
                lo += (fq * (bd >> 2)) >> 13;
                int hi = x - lo - ((qd * (bd >> 2)) >> 13);
                bd += (fq * (hi >> 2)) >> 13;
                int g = ((e2 >> 16) * a + (ea >> 16) * (32767 - a)) >> 15;
                m[k] = (bd * g) >> 16;
                ea += dA; e2 += d2;
            }
            break;
        default: {                                          // HAT: six squares, a bandpass and a highpass
            u32 q0 = v->ph[0], q1 = v->ph[1], q2 = v->ph[2], q3 = v->ph[3], q4 = v->ph[4], q5 = v->ph[5];
            u32 h0 = (HAT_STEPS[0] >> 8) * tn, h1 = (HAT_STEPS[1] >> 8) * tn, h2 = (HAT_STEPS[2] >> 8) * tn;
            u32 h3 = (HAT_STEPS[3] >> 8) * tn, h4 = (HAT_STEPS[4] >> 8) * tn, h5 = (HAT_STEPS[5] >> 8) * tn;
            for (u32 k = 0; k < (u32)CHUNK; ++k) {
                int x = (int)((q0 >> 31) + (q1 >> 31) + (q2 >> 31) + (q3 >> 31) + (q4 >> 31) + (q5 >> 31)) * 4096 - 12288;
                q0 += h0; q1 += h1; q2 += h2; q3 += h3; q4 += h4; q5 += h5;
                lo += (fq * (bd >> 2)) >> 13;
                int hi = x - lo - ((qd * (bd >> 2)) >> 13);
                bd += (fq * (hi >> 2)) >> 13;
                lp += ((bd - lp) * hq) >> 15;
                int y = ((bd - lp) * (ea >> 16)) >> 16;
                seed = next_noise(seed);
                y += (((int)seed >> 16) * ((click * (e3 >> 16)) >> 15)) >> 16;
                nz += (y - nz) >> 1;                        // lowpassed near 10 kHz (no multiply)
                m[k] = nz;
                ea += dA; e3 += d3;
            }
            v->ph[0] = q0; v->ph[1] = q1; v->ph[2] = q2; v->ph[3] = q3; v->ph[4] = q4; v->ph[5] = q5;
            break;
        }
        }
        A = nA; E2 = n2; E3 = n3;
    }

    v->A = A; v->E2 = E2; v->E3 = E3;
    if (type != HAT) { v->ph[0] = p0; v->ph[1] = p1; }
    v->lo = lo; v->bd = bd; v->lp = lp; v->nz = nz;
    v->seed = seed;
    v->t = t;

    // Gain, pan and accent, then mono to left and right in place: frame k is read from out[128 + k] before
    // out[2k] and out[2k + 1] are written, and no write reaches a frame not yet read.
    int gain = 32768, pan = 16384;
    if (val) {
        gain = clampi(val[7] >> 15, 0, 65535);              // 0 to 2 times, the knob's middle as it is
        pan = clampi(val[5] >> 16, 0, 32767);
    }
    u32 g = (v->amp * (u32)gain) >> 15;                    // up to 2 x 32,767
    u32 pl = pan <= 16384 ? 32767u : (u32)(32767 - pan) << 1;
    u32 pr = pan >= 16384 ? 32767u : (u32)pan << 1;
    u32 gl = ((g * pl) >> 15) * d->level, gr = ((g * pr) >> 15) * d->level;   // with the sound's level, Q27
    u32 sh = 27;
    while ((gl | gr) > 32767u) { gl >>= 1; gr >>= 1; --sh; }  // 15 bits each, so that a frame times them fits
    int* mono = out + FRAMES;
    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        int y = clampi(mono[k], -32767, 32767);
        int l = clampi((y * (int)gl) >> sh, -32767, 32767);
        int r = clampi((y * (int)gr) >> sh, -32767, 32767);
        out[2 * k] = l << 16;
        out[2 * k + 1] = r << 16;
    }

    if (A > QUIET) return 1;
    if (type == CLAP && (v->burst < (u32)BURSTS || E2 > QUIET)) return 1;
    v->on = 0;
    return 0;
}

// ---- The page (display thread) ----

static volatile u32 shown_where, shown_how;
static struct { u32 stood, said; } page;

extern "C" void drums808_shown(unsigned where, unsigned how) OP1F_NAMED("drums808_shown");
extern "C" void drums808_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// The pieces of the painted kit, and the one each key strikes.
enum { P_KICK, P_SNARE, P_HAT, P_TOM, P_BELL, P_CYMBAL, PIECES };
static const u8 PIECE[32] = {P_KICK, P_KICK, P_KICK, P_KICK, P_SNARE, P_SNARE, P_SNARE, P_SNARE, P_SNARE, P_SNARE, P_BELL, P_BELL,
                             P_TOM, P_TOM, P_TOM, P_TOM, P_TOM, P_TOM, P_BELL, P_HAT, P_HAT, P_HAT, P_CYMBAL, P_CYMBAL, 0, 0, 0, 0, 0, 0, 0, 0};
static const unsigned KEY_COLOUR[PIECES] = {clawd::RED, clawd::OCHRE, clawd::WHITE, clawd::LIGHT, clawd::LIGHT_BLUE, clawd::WHITE};

// What the page has seen of the strikes: when each piece of the kit was last struck, and the last of all.
static struct {
    u32 slot, count, any, last, last_at, at[PIECES];
} seen = {99u, 0, 0, 0, 0, {0}};

static void follow(u32 slot, u32 ms) {
    const u32 count = strike_count[slot];
    if (seen.slot != slot) {                              // another drum sound's page: only strikes from now on move
        seen.slot = slot;
        seen.count = count;
        seen.any = 0;
        for (u32 i = 0; i < (u32)PIECES; ++i) seen.at[i] = 0;
    }
    if (count - seen.count > 8u) seen.count = count - 8u;
    while (seen.count != count) {
        const u32 piece = PIECE[strike_key[slot][seen.count & 7u] & 31u];
        seen.at[piece] = seen.last_at = ms;
        seen.last = piece;
        seen.any = 1;
        ++seen.count;
    }
}

// How lit a piece still is, 0 to 256: from its strike down over `life` ms.
static int lit(u32 piece, u32 ms, int life) {
    if (!seen.at[piece]) return 0;
    const u32 age = ms - seen.at[piece];
    return age < (u32)life ? 256 - (int)clawd::udiv(age << 8, (u32)life) : 0;
}

static int percent(int word) { return (clampi(word >> 16, 0, 32767) * 101) >> 15; }   // a knob word as 0 to 100

struct Curtains {                                         // drawn aside, a floor under the kit
    int operator()(int x, int y) const {
        const int d = x < 240 ? 240 - x : x - 240;
        if (d < 30 + (((y - 24) * 3) >> 2)) return y > 122 ? 102 : 0;
        return d > 120 + ((140 - y) >> 2) ? 51 + ((16384 + clawd::sine(x * 1489)) >> 8) : 0;
    }
};

static void disc(void* canvas, int cx, int cy, int r, unsigned colour) {
    for (int y = -r; y <= r; y += 3) {
        int x = r;
        while (x > 0 && x * x + y * y > r * r + 3) x -= 3;
        op1f_paint_box(canvas, cx - x, cy + y, 2 * x + 3, 3, colour);
    }
}

static void drum(void* canvas, int x, int y, unsigned colour) {
    op1f_paint_box(canvas, x - 2, y - 2, 62, 34, clawd::BLACK);
    op1f_paint_box(canvas, x, y, 58, 5, colour);
    op1f_paint_box(canvas, x, y + 26, 58, 4, colour);
    op1f_paint_box(canvas, x, y + 5, 58, 21, clawd::FAINT);
    for (int i = 4; i < 54; i += 10) op1f_paint_box(canvas, x + i + 2, y + 12, 1, 7, colour);
}

static void paint(void* canvas, u32 ms, u32 where, u32 how) {
    using clawd::GREY;
    using clawd::DIM;
    using clawd::MID;
    using clawd::LIGHT;
    const u32 slot = (where - (u32)OP1F_PLACE_DRUM) & (SLOTS - 1u);
    follow(slot, ms);
    const u32 key = struck[slot] <= (u32)KEYS ? struck[slot] : 0;
    const Def* d = key ? &DEFS[key - 1u] : 0;
    const int decay = key ? percent(heard[slot][1]) : 50, snappy = key ? percent(heard[slot][3]) : 50;
    int glow[PIECES];
    for (u32 i = 0; i < (u32)PIECES; ++i) glow[i] = lit(i, ms, 160 + ((decay * 870) >> 8));
    const u32 age = seen.any ? ms - seen.last_at : 99999u;
    const bool hit = age < 90u;

    // The strike: characters thrown off the piece, more with snappy, for longer with decay.
    static const short AT[PIECES][2] = {{240, 122}, {158, 112}, {122, 64}, {322, 112}, {298, 66}, {366, 58}};
    const int life = 200 + ((decay * 896) >> 8);
    if (age < (u32)life) {
        const int many = 8 + ((snappy * 36) >> 8), a = (int)age;
        for (int i = 0; i < many; ++i) {
            const int turn = clawd::scatter((u32)i, seen.count) << 8;
            const int out = 24 + ((a * (13 + ((clawd::scatter((u32)i, seen.count + 9u) * 23) >> 8))) >> 8);
            const int x = AT[seen.last][0] + ((clawd::cosine(turn) * ((out * 358) >> 8)) >> 14);
            const int y = AT[seen.last][1] + ((clawd::sine(turn) * ((out * 205) >> 8)) >> 14);
            if (y > 28 && y < 136) op1f_paint_text(canvas, x, y, a * 3 < life ? "*" : a * 3 < life * 2 ? "+" : ".", a * 2 < life ? LIGHT : MID, 1);
        }
    }
    Curtains curtains;
    clawd::halftone(canvas, 30, 140, curtains);
    op1f_paint_box(canvas, 121, 70, 2, 68, DIM);          // the stands
    op1f_paint_box(canvas, 366, 62, 2, 76, DIM);
    for (int side = -1; side < 2; side += 2) {
        op1f_paint_line(canvas, 122, 130, 122 + side * 12, 140, 2, DIM);
        op1f_paint_line(canvas, 367, 130, 367 + side * 12, 140, 2, DIM);
    }

    // Clawd leans into what it strikes: the stick is there at once, bounces, and goes back up past its rest.
    const bool left = seen.last == (u32)P_SNARE || seen.last == (u32)P_HAT, right = seen.last > (u32)P_HAT;
    const int in = !seen.any || age > 450u ? 0 : age < 90u ? 256 : 256 - clawd::slowing(((int)(age - 90u) * 182) >> 8);
    clawd::Pose pose;
    pose.legs = clawd::NO_LEGS;
    if (in) {
        if (left || right) clawd::lean(pose, left ? -in : in, 6);
        pose.lift = -((in * 4) >> 8);
    }
    clawd::idle(pose, seen.any ? age : 1500u + (ms & 0xffffffu), 6);
    pose.left = hit && left ? -1 : 1;
    pose.right = hit && right ? -1 : 1;
    pose.eyes = hit && seen.last == (u32)P_KICK ? clawd::HAPPY : clawd::blink(ms) ? clawd::SHUT : clawd::OPEN;
    clawd::body(canvas, 204, 42, 6, pose);
    const int hx = pose.sway, hy = -pose.lift, over = age < 90u ? 0 : age < 200u ? 5 : 0;   // the stick's swing back
    if (hit && left) op1f_paint_line(canvas, 194 + hx, 64 + hy - pose.tilt, seen.last == (u32)P_HAT ? 142 : 164, seen.last == (u32)P_HAT ? 60 : 98, 3, clawd::LIGHT_OCHRE);
    else op1f_paint_line(canvas, 194 + hx, 64 + hy - pose.tilt, 176 + hx + (left ? over : 0), 44 + hy - (left ? over : 0), 3, clawd::LIGHT_OCHRE);
    if (hit && right) {
        const int x = seen.last == (u32)P_BELL ? 304 : seen.last == (u32)P_CYMBAL ? 350 : 316;
        op1f_paint_line(canvas, 286 + hx, 64 + hy + pose.tilt, x, seen.last == (u32)P_BELL ? 58 : seen.last == (u32)P_CYMBAL ? 54 : 98, 3, clawd::LIGHT_OCHRE);
    } else op1f_paint_line(canvas, 286 + hx, 64 + hy + pose.tilt, 304 + hx - (right ? over : 0), 40 + hy - (right ? over : 0), 3, clawd::LIGHT_OCHRE);

    // The kit: each piece takes its colour while its strike rings.
    const unsigned hats = glow[P_HAT] > 90 ? clawd::LIGHT_BLUE : MID, crash = glow[P_CYMBAL] > 90 ? clawd::LIGHT_OCHRE : MID;
    const int open = glow[P_HAT] > 180 ? 0 : 3;
    op1f_paint_box(canvas, 100, 64 - open, 44, 3, hats);
    op1f_paint_box(canvas, 100, 69, 44, 3, hats);
    op1f_paint_box(canvas, 118, 58 - open, 8, 6, hats);
    const int sway = glow[P_CYMBAL] > 77 ? (clawd::sine(clawd::spin(ms, 104858)) * 3 + 8192) >> 14 : 0;
    op1f_paint_line(canvas, 340, 58 + sway, 394, 58 - sway, 4, crash);
    op1f_paint_box(canvas, 362, 52, 10, 5, crash);
    const unsigned bell = glow[P_BELL] > 90 ? clawd::WHITE : GREY;
    op1f_paint_box(canvas, 298, 72, 16, 4, bell);
    op1f_paint_box(canvas, 294, 76, 24, 8, bell);
    op1f_paint_box(canvas, 290, 84, 32, 8, bell);
    op1f_paint_box(canvas, 290, 92, 32, 3, DIM);
    op1f_paint_box(canvas, 305, 95, 3, 14, DIM);
    drum(canvas, 130, 104, glow[P_SNARE] > 90 ? clawd::RED : MID);
    drum(canvas, 296, 104, glow[P_TOM] > 90 ? LIGHT : MID);
    const int r = glow[P_KICK] > 128 ? 29 : 27;
    disc(canvas, 240, 109, r + 3, clawd::BLACK);
    disc(canvas, 240, 109, r, clawd::FAINT);
    screen::circle(canvas, 240, 109, r, 4, glow[P_KICK] > 90 ? clawd::RED : MID);
    clawd::centred(canvas, 241, 102, "808", glow[P_KICK] > 90 ? clawd::WHITE : GREY, 2);
    // The kit's 24 keys in their groups' colours, a mark over the one last struck.
    for (int i = 0; i < (int)KEYS; ++i) {
        op1f_paint_box(canvas, 25 + i * 18, 146, 14, 10, KEY_COLOUR[PIECE[i]]);
        if (key == (u32)i + 1u) op1f_paint_box(canvas, 25 + i * 18, 142, 14, 2, clawd::ORANGE);
    }
    screen::Text tag;
    if (d) tag.put(d->name).put("  key ").put((int)key);
    else tag.put("play a key");
    clawd::header(canvas, "clawd 808 drums", tag.s, false, (how & (u32)OP1F_SHOWN_OFF) != 0);
    static const char* const LABELS[4] = {"tune", "decay", "tone", "attack"};
    for (u32 k = 0; k < 4u; ++k) {
        screen::Text t;
        int fraction = 0;
        if (!key) t.put("-");
        else if (k == 0u) {
            const int tune = heard[slot][0] >> 25;              // semitones, two octaves either way
            if (tune > 0) t.put("+");
            t.put(tune);
            fraction = ((tune + 24) * 1365) >> 6;
        } else {
            t.put(percent(heard[slot][k]));
            fraction = (percent(heard[slot][k]) * 2622) >> 8;
        }
        clawd::slot(canvas, k, k == 3u && d && d->role == SNAPPY ? "snappy" : LABELS[k], fraction, t.s);
    }
}

extern "C" void drums808_frame(const Op1fFrame* now) OP1F_NAMED("drums808_frame");
extern "C" void drums808_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.stood) {                                    // the base's blank page, to paint on
        if (op1f_page_stand_in(&op1f_card_clawd_808_drums, ASK, 0)) page.stood = 1;
        else if (!page.said) {
            page.said = 1;
            op1f_log(2, "../src/main/drums808.cpp", 1, "808 drums: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_clawd_808_drums && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, where, how);
}
