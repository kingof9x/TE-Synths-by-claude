// blot for the OP-1 Field: a TB-303 style synth engine, ported from op1r's blot (original OP-1) to an open-field pack.
// Made for OS 1.7.3 (the original 1.7.3+0 image), as an open-field level 9 / 10 engine. It names no firmware address
// and changes no place of the firmware.
//
// Saw / square into a resonant 4-pole low-pass whose stages load each other (the TB-303 mode of Open303's
// TeeBeeFilter), a feedback high-pass that keeps the bass under the resonance, a decaying filter envelope and accent.
//   value 0 (blue)   cutoff     30 Hz .. 15 kHz          value 4 (shift + blue)   wave    saw .. square
//   value 1 (second) reso       resonance (squelch)      value 5 (shift + second) accent  how much an accent adds
//   value 2 (third)  env mod    0 .. 5 octaves           value 6 (shift + third)  drive   1x .. 3x into the soft clip
//   value 3 (red)    decay      40 .. 640 ms             value 7 (shift + red)    level   output level (new here)
// Every value runs 0 .. 32767, the same words op1r's blot read from its knobs, so the DSP below takes them unchanged.
// Accent: a note of MIDI velocity 100 or more sweeps the filter further (+ accent x 2 octaves), decays faster (about a
// third of the decay value's time, 42 .. 230 ms) and plays louder. Slide: the unit's own portamento in mono / legato.
// The unit applies the amp envelope, velocity gain, glide and the play modes itself.
//
// What changed from op1r's blot.c (everything else, the arithmetic included, is the same, sample for sample):
//   - the voice: open-field hands `render` a block struct (Op1fVoiceBlock) and per-voice memory instead of op1r's
//     voice object, note_on / note_off callbacks and globals. Note-on is the OP1F_VOICE_BEGINS bit; a voice handed
//     anew (OP1F_VOICE_FRESH) starts from rest and stays silent until its first note.
//   - pitch: op1r read a per-sample phase increment array; open-field hands one step per block (glide and bend
//     included). Both are 2^32 per cycle at 88,200 Hz, so the step fills the array blot_dsp.s reads.
//   - the rate: op1r's voices already ran at 88,200 Hz (OP1_VOICE_RATE, 2x oversampled), the same rate open-field
//     hands an engine. blot_tables.h, AC_HP_C and the decay step were re-derived for 88,200 Hz (gen_tables.py, the
//     same formulas) and come out identical.
//   - division: the two divisions per block (the decay step and the polyBLEP reciprocal) are a shift-and-subtract loop
//     (udiv below): an engine's render may call no runtime helper. It gives the same quotient.
//   - accent: velocity >= 100 from the block's velocity (MIDI velocity in its top byte) instead of op1r's velocity
//     gain; the accent amount is its own value (op1r read 0 as 20,000 for sounds made before it existed: not here).
//   - output: open-field takes signed Q1.31 words; blot's 16-bit sample times `level` (full travel is exactly 1.0).
//   - all of a voice's state lives in the memory `render` is handed (op1r kept one shared block struct): so blot may
//     sound on several sounds at once and says so to the base (op1f_extra_engine_twice, as pluck does).
//   - the page: the base's blank page with the eight values painted in two rows (as open-field's pluck), in place of
//     op1r's smiley screen.
//
// Filter: the TB-303 mode of Open303's TeeBeeFilter (rosic_TeeBeeFilter), (c) 2009 Robin Schmidt (www.rs-met.com),
// MIT License (see NOTICE): the coefficients b0 (rational) and k (polynomial) of the cutoff, the stage updates, the
// 150 Hz feedback high-pass and the gain g; the tables are made by gen_tables.py. Added in op1r's blot: a soft clip in
// the feedback, 32-bit states, the output stage.
//   y0 = in - hp(k y4);  y1 += 2 b0 (y0 - y1 + y2);  y2 += b0 (y1 - 2 y2 + y3);  y3 += b0 (y2 - 2 y3 + y4);  y4 += b0 (y3 - 2 y4)
//
// blot: Copyright (C) 2026 pcppcp (op1r; the ladder port with Serhii Tonkoshkuryk). This port: Copyright (C) 2026 the
// op1-acid contributors. This program is free software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version, with op1r's additional permission (see NOTICE). It is distributed WITHOUT ANY
// WARRANTY; see the GNU General Public License (LICENSE) for details.
//
// Compiled for the PC with OP1F_HOST and BLOT_ENGINE_ONLY defined (blot/test/blot_host_test.cpp): the render and its
// C oscillator, without the page.

#include "build_r6e_card.h"

typedef unsigned int u32;
typedef int i32;
typedef unsigned short u16;
typedef short i16;
typedef unsigned short uint16_t;    // blot_tables.h's types (the module is built without a C library's headers)
typedef short int16_t;

extern "C" const Op1fCard op1f_card_blot OP1F_NAMED("op1f_card_blot");

enum { VALUES = 8, FRAMES = 128, VOICE_BYTES = 1024, ASK = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52 };
enum { CUTOFF = 0, RESO = 1, ENVMOD = 2, DECAY = 3, WAVE = 4, ACCENT = 5, DRIVE = 6, LEVEL = 7 };

#include "blot_tables.h"

#define AC_ACCENT_VELOCITY 100      /* MIDI velocity of an accented note */
#define AC_ACCENT_TAU(t) (30 + (((t) * 5) >> 4))   /* ms: an accented note's decay follows the knob's: 42 .. 230 ms */
#define AC_HP_C 693                 /* feedback high-pass, Q16: c / (1 + c), c = 2 pi 150 Hz / 88200 */
#define AC_R_MAX 32440              /* resonance cap, Q15 (0.99) */
#define AC_STATE_MAX (1 << 24)      /* bound for the ladder / high-pass states: 16x full scale */

static inline i32 clip(i32 x, i32 m) { return x > m ? m : (x < -m ? -m : x); }
static inline i32 soft(i32 x)       /* x - x^3 / 3 on +-32767: +-21845 at the ends, slope 0 there */
{
    x = clip(x, 32767);
    i32 x2 = (x * x) >> 15;
    return x - ((((x2 * x) >> 15) * 10923) >> 15);
}
/* d c / 65536 for a 32-bit d and a 16-bit unsigned c, exact (floor), in two 16-bit products */
static inline i32 mq16(i32 d, u32 c)
{
    return (d >> 16) * (i32)c + (i32)((((u32)d & 0xFFFFu) * c) >> 16);
}
/* n / d, unsigned, by shifts and subtractions (an engine's render calls no runtime division); d below 2^31 */
static inline u32 udiv(u32 n, u32 d)
{
    u32 q = 0, r = 0;
    for (int bit = 31; bit >= 0; --bit) {
        r = (r << 1) | ((n >> bit) & 1u);
        if (r >= d) { r -= d; q |= 1u << bit; }
    }
    return q;
}

/* ---- the sample loop, two passes: the oscillator (osc >> 1 into out[], blot_dsp.s or the C below), then the ladder
 * and the output stage in place (C). The coefficients per 8 samples (b0, k, g) and the gains are worked out per block.
 * bl_blk keeps op1r blot's layout: blot_dsp.s reads p, inc, out, wave, rinv, sh and w by offset. */
struct bl_blk {
    u32  p;                     /*  0 oscillator phase (in / out) */
    i32  y[4];                  /*  4 ladder stages y1 .. y4, Q20 (in / out) */
    const i32* inc;             /* 20 the phase step per sample */
    i16* out;                   /* 24 */
    i32  k;                     /* 28 (unused) */
    i32  wave;                  /* 32 saw .. square, Q15 (0: the 2nd saw is skipped) */
    i32  cd;                    /* 36 (unused) */
    i32  gain;                  /* 40 output gain, Q15 */
    i32  rinv;                  /* 44 polyBLEP reciprocal, 16384 .. 32768 */
    i32  sh;                    /* 48 its shift */
    i16  g[16];                 /* 52 (unused) */
    u32  w;                     /* 84 fast path (blot_dsp.s): both polyBLEP terms are 0 and the clip idle while the phase
                                 *    is >= w from a wrap; 0: no fast path (high notes) */
    i32  hp;                    /* 88 feedback high-pass state, Q20 (in / out) */
    u16  b0[16];                /* 92 stage coefficient per 8 samples, Q16 */
    u16  kq[16];                /* 124 feedback k = kp r, Q8 */
    u16  gg[16];                /* 156 output gain g x drive, Q12 (<= 65535) */
};
#ifdef __bfin__
static_assert(__builtin_offsetof(bl_blk, inc) == 20 && __builtin_offsetof(bl_blk, wave) == 32 && __builtin_offsetof(bl_blk, rinv) == 44 &&
              __builtin_offsetof(bl_blk, w) == 84, "bl_blk layout (blot_dsp.s)");
#endif

/* One voice's memory, zeroed by the base before it is handed and cleared again by blot_reset. */
struct Voice {
    bl_blk b;                   /* phase, ladder and high-pass states, and the block's coefficients */
    i32 env;                    /* filter envelope, Q24 */
    u32 sounding;               /* a note began since the voice was handed over */
    u32 acc;                    /* the note is accented */
    i32 inc[FRAMES];            /* the block's phase step, once per sample (what blot_dsp.s reads) */
    i16 osc[FRAMES];            /* the oscillator pass, then the ladder's output, 16-bit */
};
static_assert(sizeof(Voice) <= (unsigned)VOICE_BYTES, "a voice's memory fits the ask's voice_bytes");

/* q / di in Q15 (rinv = 2^29 / (di >> sh) of the block's step), capped at 32767 */
static inline i32 bl_frac(u32 q, int sh, u32 rinv)
{
    u32 a = q >> sh; if (a > 65535u) a = 65535u;
    u32 t = (a * rinv) >> 14;
    return t > 32767u ? 32767 : (i32)t;
}
/* a saw at phase q with both polyBLEP halves, branch-free */
static inline i32 bl_saw(u32 q, int sh, u32 rinv)
{
    i32 x = (i32)(q ^ 0x80000000u) >> 16;                               /* (q >> 16) - 32768 */
    i32 e = 32768 - bl_frac(q, sh, rinv), t = 32768 - bl_frac(0u - q, sh, rinv);
    x += ((e * e) >> 15) - ((t * t) >> 15);
    return clip(x, 32767);
}

#if defined(__bfin__) && !defined(BLOT_C_REF)
extern "C" void bl_osc(bl_blk* b) OP1F_NAMED("_bl_osc");             /* blot_dsp.s */
#else
static void bl_osc(bl_blk* b)
{
    u32 p = b->p;
    const i32 sh = b->sh, wave = b->wave;
    const u32 rinv = (u32)b->rinv;
    for (int n = 0; n < FRAMES; n++) {
        p += (u32)b->inc[n];
        i32 osc = bl_saw(p, sh, rinv);
        if (wave) osc -= (bl_saw(p + 0x80000000u, sh, rinv) * wave) >> 15;   /* saw .. square */
        b->out[n] = (i16)(osc >> 1);                                    /* +-32767 */
    }
    b->p = p;
}
#endif

/* the ladder and the output stage, in place on out[] (the oscillator's osc >> 1, +-16383; 1.0 = 32768 = 2^20 in a state) */
static void bl_ladder(bl_blk* b)
{
    i32 y1 = b->y[0], y2 = b->y[1], y3 = b->y[2], y4 = b->y[3], hp = b->hp;
    const i32 gain = b->gain;
    for (int j = 0; j < FRAMES / 8; j++) {
        const u32 c1 = b->b0[j], c2 = 2 * c1;
        const i32 kq = b->kq[j], gg = b->gg[j];
        for (int i = 0; i < 8; i++) {
            const int n = j * 8 + i;
            /* feedback k y4 (in Q20: 16-bit units << 5), high-passed, soft clipped at +-2.0 */
            i32 s4 = clip(y4 >> 5, 65535);
            i32 o = ((s4 * kq) >> 3) - hp;
            hp += mq16(o, AC_HP_C);
            i32 u = (i32)b->out[n] * 32 - soft(clip(o >> 6, 32767)) * 64;
            y1 += mq16(u - y1 + y2, c2);
            y2 += mq16(y1 - 2 * y2 + y3, c1);
            y3 += mq16(y2 - 2 * y3 + y4, c1);
            y4 += mq16(y3 - 2 * y4, c1);
            /* output: g y4 (the filter's 2 g y4 at half level) x drive, soft clipped */
            i32 v = clip(y4 >> 5, 32767);
            i32 q = soft((v * gg) >> 12);
            q = clip(q + (q >> 1), 32767);                              /* soft() peaks at +-21846: +-32769 here */
            b->out[n] = (i16)((q * gain) >> 15);
        }
    }
    b->y[0] = y1; b->y[1] = y2; b->y[2] = y3; b->y[3] = y4; b->hp = hp;
}

static void silence(int* out)
{
    for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
}

// What `render` is handed holds the values in the pack's own numbers, each 0 to 32767.
extern "C" void blot_render(const Op1fVoiceBlock* now) OP1F_NAMED("blot_render");
extern "C" void blot_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0) { silence(out); return; }
    bl_blk* b = &v->b;
    const int* params = now->values;
    if (now->events & (u32)OP1F_VOICE_FRESH) {           // handed anew: start from rest, silent until a note begins
        b->p = 0;
        b->y[0] = b->y[1] = b->y[2] = b->y[3] = 0;
        b->hp = 0;
        v->env = 0;
        v->sounding = 0;
        v->acc = 0;
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {          // op1r's note_on: the envelope from the top; phase and filter run on
        v->env = 1 << 24;
        v->sounding = 1;
        v->acc = (u32)(now->velocity >> 24) >= (u32)AC_ACCENT_VELOCITY ? 1u : 0u;
    }
    if (!v->sounding) { silence(out); return; }
    i32 acc = v->acc ? (params[ACCENT] > 0 ? params[ACCENT] : 0) : 0;  /* accent amount, Q15 */

    /* per block: cutoff / env mod in Q12 octaves, resonance, decay step, waveform, gains */
    i32 base = (params[CUTOFF] * (9 * 4096)) >> 15;                     /* 30 Hz .. 15 kHz */
    i32 em = ((params[ENVMOD] * (5 * 4096)) >> 15) + ((acc * (2 * 4096)) >> 15);
    i32 rk = params[RESO] < 0 ? 0 : params[RESO], rd = rk >> 11, rf = rk & 2047;
    i32 r = ac_rsk[rd] + (((ac_rsk[rd + (rd < 16)] - ac_rsk[rd]) * rf) >> 11);   /* resonance, Q15 */
    if (r > AC_R_MAX) r = AC_R_MAX;
    i32 kd = params[DECAY] < 0 ? 0 : params[DECAY] >> 11, kf = params[DECAY] < 0 ? 0 : params[DECAY] & 2047;
    i32 tau = ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11);
    if (v->acc) tau = AC_ACCENT_TAU(tau);
    i32 dstep = (i32)udiv(1342177280u, 882u * (u32)tau);              /* 8 / (88.2 tau) per 8 samples, Q24 */
    b->wave = params[WAVE] > 0 ? params[WAVE] : 0;                      /* saw .. square, Q15 */
    i32 drive = 4096 + ((params[DRIVE] > 0 ? params[DRIVE] : 0) >> 2);  /* 1x .. 3x, Q12 */
    b->gain = 19661 + ((acc * 13106) >> 15);                            /* 0.6, accent up to 1.0 */
    i32 level = params[LEVEL] < 0 ? 0 : params[LEVEL] >= 32767 ? 32768 : params[LEVEL];   /* Q15; full travel 1.0 */

    /* polyBLEP fraction t = p / inc in Q15 without a per-sample division: rinv from this block's step */
    u32 inc0 = now->step < 16384u ? 16384u : now->step;
    int sh = 0;
    while ((inc0 >> sh) >= 32768u) sh++;
    b->sh = sh;
    b->rinv = (i32)udiv(1u << 29, inc0 >> sh);                          /* 16384 .. 32768 */
    b->w = inc0 < (1u << 28) ? (2 * inc0 > 65536u ? 2 * inc0 : 65536u) : 0;

    /* the states stay in their range, as op1r's blot keeps them: a state beyond AC_STATE_MAX starts the filter from rest
     * (in op1r that guarded against another engine's bytes; here it is reached only with every value at its top on the
     * lowest notes), and the states are clamped to it */
    u32 big = 0;
    for (int i = 0; i < 4; i++) big |= (u32)b->y[i] + (u32)AC_STATE_MAX > 2u * AC_STATE_MAX;
    big |= (u32)b->hp + (u32)AC_STATE_MAX > 2u * AC_STATE_MAX;
    if (big) { b->y[0] = b->y[1] = b->y[2] = b->y[3] = 0; b->hp = 0; }
    for (int i = 0; i < 4; i++) b->y[i] = clip(b->y[i], AC_STATE_MAX);
    b->hp = clip(b->hp, AC_STATE_MAX);
    i32 env = v->env < 0 ? 0 : (v->env > (1 << 24) ? 1 << 24 : v->env);
    for (int j = 0; j < FRAMES / 8; j++) {                              /* envelope and coefficients every 8 samples */
        env -= (env >> 12) * (dstep >> 4) >> 8;
        i32 o = base + ((env >> 9) * em >> 15);                         /* env Q15 x em (<= 7 octaves) */
        if (o > (AC_G_N - 1) * 512 - 1) o = (AC_G_N - 1) * 512 - 1;
        i32 i = o >> 9, f = o & 511;
        i32 kp = ac_kp[i] + (((ac_kp[i + 1] - ac_kp[i]) * f) >> 9);     /* Q8 */
        b->b0[j] = (u16)(ac_b0[i] + (((ac_b0[i + 1] - ac_b0[i]) * f) >> 9));
        b->kq[j] = (u16)((kp * r) >> 15);                               /* k = kp r */
        i32 g = (kp * 15421) >> 14;                                     /* kp / 17, Q12 */
        g = (((g - 4096) * r) >> 15) + 4096;                            /* (g - 1) r + 1 */
        g = (g * (32768 + r)) >> 15;                                    /* x (1 + r) */
        g = (g * drive) >> 12;
        b->gg[j] = (u16)(g > 65535 ? 65535 : g);
    }
    for (u32 k = 0; k < (u32)FRAMES; ++k) v->inc[k] = (i32)now->step;
    b->inc = v->inc;
    b->out = v->osc;
    bl_osc(b);
    bl_ladder(b);
    v->env = env;
    for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = (int)v->osc[k] * level * 2;   /* Q15 x Q15 x 2 = Q1.31 */
}

// On the display thread at the frame after a voice was handed to the engine: its memory cleared.
extern "C" void blot_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("blot_reset");
extern "C" void blot_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)VOICE_BYTES / 4u; ++i) words[i] = 0;
}

#ifndef BLOT_ENGINE_ONLY
// ---------------------------------------------------------------- the page

// Base 59's call, weak: on an older base its address is 0 and blot runs as before.
extern "C" int op1f_extra_engine_twice(const Op1fCard* card, const char* name) OP1F_NAMED("op1f_extra_engine_twice") __attribute__((weak));

static const unsigned COLOURS[4] = {OP1F_COLOUR(0x3c, 0x60, 0x87), OP1F_COLOUR(0x8a, 0x65, 0x3c), OP1F_COLOUR(0xa2, 0xa4, 0xa6), OP1F_COLOUR(0xe5, 0x28, 0x17)};
static const unsigned NAME_GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6);
static const unsigned DARK_GREY = OP1F_COLOUR(0x37, 0x3d, 0x42);
static const int MIDDLES[4] = {60, 180, 300, 420};
static const char NAMES[VALUES][8] = {"cutoff", "reso", "env mod", "decay", "wave", "accent", "drive", "level"};
enum { TOP_Y = 24, TOP_SCALE = 2, TOP_NAME_Y = 52, RULE_Y = 74, LOW_Y = 96, LOW_SCALE = 2, LOW_NAME_Y = 118, RULE_X = 16, RULE_WIDE = 448 };

static volatile u32 shown_where, shown_how;
static struct { u32 stood, refusal_said, twice; } page;

extern "C" void blot_shown(unsigned where, unsigned how) OP1F_NAMED("blot_shown");
extern "C" void blot_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }

static char* put_number(char* out, u32 u) {
    char digits[12];
    u32 d = 0;
    do {                                                  // by subtraction: nothing is divided
        u32 tens = 0;
        while (u >= 10u) { u -= 10u; ++tens; }
        digits[d++] = (char)('0' + u);
        u = tens;
    } while (u && d < 11u);
    while (d) *out++ = digits[--d];
    *out = 0;
    return out;
}

static void percent(char* p, i32 v) { put(put_number(p, (u32)((v * 100 + 16383) >> 15)), "%"); }

// What each value means, in the units op1r's blot showed.
static void describe(char* text, u32 i, i32 v) {
    if (v < 0) v = 0;
    if (v > 32767) v = 32767;
    switch (i) {
    case CUTOFF: {                                        // 30 Hz x 2^(9 v / 32768), 2^frac ~ 1 + f (0.657 + 0.343 f)
        i32 o = v * 9, oi = o >> 15, of = o & 32767;
        i32 hz = ((30 << oi) * (32768 + ((of * (21529 + ((11239 * of) >> 15))) >> 15))) >> 15;
        if (hz < 1000) { put(put_number(text, (u32)hz), "hz"); break; }
        u32 k = 0, h = (u32)hz;
        while (h >= 1000u) { h -= 1000u; ++k; }
        u32 tenth = 0;
        while (h >= 100u) { h -= 100u; ++tenth; }
        char* p = put_number(text, k);
        p = put(p, ".");
        put(put_number(p, tenth), "khz");
        break;
    }
    case DECAY: {
        i32 kd = v >> 11, kf = v & 2047;
        put(put_number(text, (u32)(ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11))), "ms");
        break;
    }
    case WAVE:
        if (v < 328) put(text, "saw");
        else if (v > 32440) put(text, "square");
        else percent(text, v);
        break;
    case DRIVE: {                                         // x1.0 .. x3.0
        u32 d = 10u + (u32)((v * 20) >> 15), whole = 0;
        while (d >= 10u) { d -= 10u; ++whole; }
        char* p = put(text, "x");
        p = put_number(p, whole);
        p = put(p, ".");
        put_number(p, d);
        break;
    }
    default:
        percent(text, v);
    }
}

static void centred(void* canvas, int middle, int y, const char* text, unsigned colour, int scale) {
    int n = 0;
    while (text[n]) ++n;
    op1f_paint_text(canvas, middle - (((6 * n - 1) * scale) >> 1), y, text, colour, scale);
}

static void paint(void* canvas, u32 where, u32 how) {
    char text[16];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        int value = 0;
        int got = op1f_param_heard(&op1f_card_blot, ASK, where, i, &value);   // as the sound plays it
        if (got == 0) describe(text, i, value);
        else { text[0] = '-'; text[1] = 0; }
        u32 top = i < 4u;
        int middle = MIDDLES[i & 3u];
        centred(canvas, middle, top ? TOP_Y : LOW_Y, text, COLOURS[i & 3u], top ? TOP_SCALE : LOW_SCALE);
        centred(canvas, middle, top ? TOP_NAME_Y : LOW_NAME_Y, NAMES[i], NAME_GREY, 1);
    }
    op1f_paint_box(canvas, RULE_X, RULE_Y, RULE_WIDE, 1, DARK_GREY);
    if (how & (u32)OP1F_SHOWN_OFF) centred(canvas, 240, 150, "switched off", COLOURS[3], 1);
}

extern "C" void blot_frame(const Op1fFrame* now) OP1F_NAMED("blot_frame");
extern "C" void blot_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.stood) {                                    // the base's blank page, to paint on
        if (op1f_page_stand_in(&op1f_card_blot, ASK, 0)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "blot.cpp", 1, "blot: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    // Everything of a note lives in the voice memory `render` is handed, nothing in statics: so blot may sound on
    // several sounds at once, the unit's own and a pack's extra sounds, and says so to the base.
    if (!page.twice && &op1f_extra_engine_twice != 0) page.twice = op1f_extra_engine_twice(&op1f_card_blot, "blot") ? 1u : 0u;
    u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_blot && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, where, how);
}
#endif
