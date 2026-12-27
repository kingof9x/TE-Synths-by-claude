/* A synthesized drum kit as an op1r synth engine: each key plays one drum. Shared by the 808 drums and 909 drums
 * plugins, which give it their table of sounds (DK_SOUNDS, 24 entries: the OP-1's 24 keys, F to E twice) and their
 * names. Include it once, after defining DK_SOUNDS, from the plugin's C file.
 *
 * Four models, all at the voice rate (88.2 kHz), integers only:
 *   DK_TONE   one or two sines with a pitch drop, plus high-passed noise with its own decay: kicks, snares, toms,
 *             congas, rim shot, claves, maracas
 *   DK_METAL  six square oscillators at the 808's cymbal frequencies, high-passed, with noise mixed in: hats, cymbals
 *   DK_BELL   two squares through a band-pass: the cowbell
 *   DK_CLAP   band-passed noise in three quick bursts and a tail
 * Knobs, for the whole kit: blue tune (-12 .. +12 semitones), green decay (x 0.25 .. x 4), white tone (dark .. bright),
 * red snap (the noise part of snares, claps and toms; the click of kicks).
 * A closed hat closes a ringing open hat (sounds with the same choke group; the ones flagged DK_OPEN are closed).
 * The key is read from the note's pitch increment, so the keys keep their drums in every octave (the kit repeats
 * every two octaves).
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#ifndef DRUMKIT_H
#define DRUMKIT_H
#include "clawd.h"

enum { DK_TONE, DK_METAL, DK_BELL, DK_CLAP };
#define DK_OPEN 0x80            /* in choke: this sound is the one a group's other sounds close */
typedef struct {
    uint8_t  kind;
    uint8_t  choke;             /* 0 none, else a group number, | DK_OPEN */
    uint8_t  piece;             /* which piece of the drawn kit it lights (the plugin's own numbering) */
    uint16_t f1, f2;            /* Hz: the two sines (f2 0: one); DK_METAL: f1 = high-pass corner; DK_BELL: the squares */
    uint16_t decay;             /* ms, time constant of the body at the decay knob's centre */
    uint16_t pdepth;            /* pitch drop: how far above f1 it starts, Q8 (256: an octave up) */
    uint16_t ptime;             /* ms, time constant of the pitch drop */
    uint16_t noise;             /* noise level, Q15 */
    uint16_t ndecay;            /* ms, time constant of the noise */
    uint16_t level;             /* Q15 */
    const char *name;
} dk_sound;

#define DK_KEYS 24
#define DK_LOW_KEY 53           /* MIDI note of the OP-1's lowest key at octave 0 (F) */

typedef struct {
    uint32_t ph[6];
    int32_t  env, nenv, penv;   /* body, noise and pitch envelopes, Q24 */
    int32_t  f0, f1;            /* filter states */
    uint32_t seed;
    uint16_t age;               /* in 16-sample steps */
    uint8_t  sound, fresh, on, choked;
} dk_state;
typedef struct { uint32_t vtable; uint16_t tag; } dk_voice;
#define DK_TAG 0xD707
static dk_state dk_s[OP1_VOICES];
static const dk_sound DK_SOUNDS[DK_KEYS];   /* the plugin's table, defined after this header */

volatile uint32_t dk_hits;      /* notes so far (screen) */
volatile uint8_t dk_last;       /* the key (0..23) of the last note (screen) */
volatile int16_t dk_level[DK_KEYS];   /* loudest envelope per key, Q15 (screen) */

/* increments of MIDI notes 108 .. 119 at 88.2 kHz (2^32 = one cycle): the key of a note is found from them */
static const uint32_t dk_top[12] = { 203826527u, 215946650u, 228787473u, 242391852u, 256805190u, 272075590u,
                                     288254016u, 305394463u, 323554134u, 342793637u, 363177180u, 384772791u };
static int dk_key_of(uint32_t inc)
{
    int oct = 0;
    if (inc < 1024u) inc = 1024u;
    while (inc < 197936871u) { inc <<= 1; oct++; }                    /* below note 108 less a quarter tone */
    while (inc >= 395873742u) { inc >>= 1; oct--; }
    int i = 0;
    while (i < 11 && inc >= dk_top[i] + ((dk_top[i + 1] - dk_top[i]) >> 1)) i++;
    int note = 108 + i - 12 * oct;
    int k = (note - DK_LOW_KEY) % DK_KEYS;
    return k < 0 ? k + DK_KEYS : k;
}
/* 2^(x / 4096) for x in -4096 .. 8192 (an octave down to two up), Q12 */
static int32_t dk_pow2(int32_t x)
{
    int32_t o = 4096;
    while (x >= 4096) { o <<= 1; x -= 4096; }
    while (x < 0) { o >>= 1; x += 4096; }
    return (o * (4096 + ((x * (2692 + ((x * 1404) >> 12))) >> 12))) >> 12;   /* 1 + x (0.657 + 0.343 x) */
}

static void dk_note_on(void *self, const int16_t *params)
{
    dk_voice *v = (dk_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    (void)params;
    if (vi >= OP1_VOICES) return;
    v->tag = 0;
    dk_s[vi].fresh = 1; dk_s[vi].on = 1; dk_s[vi].choked = 0;
    v->tag = DK_TAG;
}

static const uint16_t dk_metal_hz[6] = { 205, 304, 370, 523, 540, 800 };   /* the 808's six cymbal oscillators */

static void dk_render(void *self, int16_t *out, const int16_t *params)
{
    dk_voice *v = (dk_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    if (v->tag != DK_TAG || vi >= OP1_VOICES || !dk_s[vi].on) {
        for (int n = 0; n < OP1_BLOCK; n++) out[n] = 0;
        return;
    }
    dk_state *s = &dk_s[vi];
    if (s->fresh) {                                                     /* the note's first block: which drum */
        int key = dk_key_of((uint32_t)OP1_PITCH_INC[0]);
        if (s->sound < DK_KEYS) dk_level[s->sound] = 0;                 /* (the drum this voice played before) */
        s->sound = (uint8_t)key; s->fresh = 0;
        for (int i = 0; i < 6; i++) s->ph[i] = 0;
        s->env = s->nenv = s->penv = 1 << 24;
        s->f0 = s->f1 = 0; s->age = 0;
        s->seed = 0xACE1u + vi * 7919u;
        const dk_sound *d = &DK_SOUNDS[key];
        if (d->choke)
            for (unsigned o = 0; o < OP1_VOICES; o++)
                if (o != vi && dk_s[o].on && DK_SOUNDS[dk_s[o].sound].choke == ((d->choke & 0x7F) | DK_OPEN)) dk_s[o].choked = 1;
        dk_last = (uint8_t)key; dk_hits = dk_hits + 1;
    }
    const dk_sound *d = &DK_SOUNDS[s->sound];
    const int16_t *sine = op1_sin_tab();
    int32_t tune = dk_pow2(((cw_k(params[0]) - 16384) * 4096) >> 14);  /* -12 .. +12 semitones, Q12 */
    int32_t dmul = dk_pow2(((16384 - cw_k(params[1])) * 4096) >> 13);  /* decay rate x 4 .. x 0.25, Q12 */
    int32_t tone = cw_k(params[2]), snap = cw_k(params[3]);
    int32_t gain = (op1_voice_vel_gain(self) * d->level) >> 15;
    /* envelope steps per 16 samples, Q16: 16 / (88.2 tau_ms) */
    int32_t kd = (11889 / d->decay) * dmul >> 12, kn = d->ndecay ? (11889 / d->ndecay) * dmul >> 12 : 0;
    int32_t kp = d->ptime ? 11889 / d->ptime : 0;
    if (s->choked) kd = kn = 4000;                                      /* closed: gone in a few ms */
    if (kd > 30000) kd = 30000;
    if (kn > 30000) kn = 30000;
    uint32_t i1 = ((uint32_t)d->f1 * 48696u >> 12) * (uint32_t)tune, i2 = ((uint32_t)d->f2 * 48696u >> 12) * (uint32_t)tune;
    uint32_t im[6];
    if (d->kind == DK_METAL)
        for (int i = 0; i < 6; i++) im[i] = ((uint32_t)dk_metal_hz[i] * 2u * 48696u >> 12) * (uint32_t)tune;
    int32_t env24 = s->env, nenv24 = s->nenv, penv24 = s->penv, f0 = s->f0, f1 = s->f1, env = 0, nenv = 0;
    uint32_t seed = s->seed;
    int32_t nlev = d->kind == DK_METAL ? d->noise : (d->noise * (8192 + (snap * 3 >> 2))) >> 15;   /* snap: x 0.25 .. x 1 */
    /* filters: the noise high-pass of DK_TONE and the band of the clap follow tone; the metal's corner is f1 */
    int32_t hpc = d->kind == DK_METAL ? 2000 + (int32_t)d->f1 * 2 + (tone >> 2) : 1500 + (tone >> 1);   /* one-pole, Q15 */
    int32_t bpf = d->kind == DK_BELL ? 3100 : 1800 + (tone >> 4);       /* state-variable f, Q15 (about 2 sin(pi f / fs)) */

    for (int j = 0; j < OP1_BLOCK / 16; j++) {
        if (d->kind == DK_CLAP && s->age < 165 && (s->age == 55 || s->age == 110)) nenv24 = 1 << 24;   /* bursts at 10 and 20 ms */
        if (s->age < 65535) s->age++;
        env24 -= ((env24 >> 12) * kd) >> 4;
        nenv24 -= ((nenv24 >> 12) * (d->kind == DK_CLAP && s->age < 165 ? 2600 : kn)) >> 4;
        penv24 -= ((penv24 >> 12) * kp) >> 4;
        env = env24 >> 9; nenv = nenv24 >> 9;
        const int32_t penv = penv24 >> 9;
        const uint32_t pm = (uint32_t)(4096 + (((int32_t)d->pdepth * penv) >> 11));   /* pitch multiplier, Q12 */
        const uint32_t d1 = (i1 >> 12) * pm, d2 = (i2 >> 12) * pm;
        const int32_t nl = (nlev * nenv) >> 15;
        int16_t *o = out + j * 16;
        switch (d->kind) {
        case DK_TONE:
            for (int i = 0; i < 16; i++) {
                s->ph[0] += d1;
                int32_t x = sine[s->ph[0] >> 19];
                if (d2) { s->ph[1] += d2; x = (x + (sine[s->ph[1] >> 19] >> 1)) * 21845 >> 15; }
                x = (x * env) >> 15;
                if (nl > 16) {
                    seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);
                    int32_t nz = (int32_t)(seed & 0xFFFFu) - 32768;
                    f0 += ((nz - f0) * hpc) >> 15;                      /* low-pass; the noise used is what is above it */
                    x += ((nz - f0) * nl) >> 15;
                }
                x = x > 32767 ? 32767 : (x < -32767 ? -32767 : x);
                x -= (((((x * x) >> 15) * x) >> 15) * 10923) >> 15;
                o[i] = op1_sat16(((x + (x >> 1)) * gain) >> 15);
            }
            break;
        case DK_METAL:
            for (int i = 0; i < 16; i++) {
                int32_t x = 0;
                for (int q = 0; q < 6; q++) { s->ph[q] += im[q]; x += (int32_t)(s->ph[q] >> 31) * 2 - 1; }
                x *= 5000;
                if (nl > 16) {
                    seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);
                    x += (((int32_t)(seed & 0xFFFFu) - 32768) * nl) >> 15;
                }
                f0 += ((x - f0) * hpc) >> 15;                           /* two high-pass poles */
                int32_t h = x - f0;
                f1 += ((h - f1) * hpc) >> 15;
                h -= f1;
                o[i] = op1_sat16((((h * env) >> 15) * gain) >> 15);
            }
            break;
        case DK_BELL:
            for (int i = 0; i < 16; i++) {
                s->ph[0] += d1; s->ph[1] += d2;
                int32_t x = ((int32_t)(s->ph[0] >> 31) + (int32_t)(s->ph[1] >> 31) - 1) * 9000;
                f0 += (f1 * bpf) >> 15;                                 /* band-pass: f1 is the band, f0 the low */
                f1 += ((x - f0 - (f1 >> 1)) * bpf) >> 15;
                o[i] = op1_sat16((((f1 * env) >> 15) * gain) >> 14);
            }
            break;
        default:                                                        /* DK_CLAP */
            for (int i = 0; i < 16; i++) {
                seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);
                int32_t x = ((int32_t)(seed & 0xFFFFu) - 32768) >> 1;
                f0 += (f1 * bpf) >> 15;
                f1 += ((x - f0 - (f1 >> 1)) * bpf) >> 15;
                int32_t e = s->age < 165 ? nenv : env;
                o[i] = op1_sat16((((f1 * e) >> 15) * gain) >> 14);
            }
        }
    }
    s->env = env24; s->nenv = nenv24; s->penv = penv24; s->f0 = f0; s->f1 = f1; s->seed = seed;
    int32_t nl = d->kind == DK_TONE ? (nlev * nenv) >> 15 : 0, loud = nl > env ? nl : env;
    dk_level[s->sound] = (int16_t)loud;
    if (env < 40 && (nl < 40 || d->kind != DK_TONE) && s->age > 200) { s->on = 0; dk_level[s->sound] = 0; }   /* rung out: silent until the next note */
}

/* knob texts, the same for every kit */
static void dk_values(const int16_t *k, char val[4][16])
{
    int st = ((cw_k(k[0]) - 16384) * 12 + (cw_k(k[0]) >= 16384 ? 8192 : -8192)) / 16384;
    char *p = val[0];
    if (st > 0) *p++ = '+';
    cw_num(p, st);
    cw_num(val[1], (cw_k(k[1]) * 100 + 16383) >> 15);
    cw_num(val[2], (cw_k(k[2]) * 100 + 16383) >> 15);
    cw_num(val[3], (cw_k(k[3]) * 100 + 16383) >> 15);
}
#endif
