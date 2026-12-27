// SPDX-License-Identifier: MIT
// timestretch for the OP-1 Field (open-field): the sound-making core.
//
// This file has no open-field names in it, so the same code runs inside the pack (timestretch.cpp hands it each
// voice's block) and inside the computer test (tests/stretch_test.cpp). Audio-thread rules (docs/level-9.md of
// open-field): whole numbers only, no float, no 64-bit multiply, no division (the one quotient a block needs is worked
// out by shifts and subtractions, as open-field's `pluck` does), no calls: every function here is forced inline.
//
// It plays one region of a drum sound's sample (the key's start to its end) in one of two ways:
//   repitch      read faster or slower: tempo and pitch move together, like a record
//   timestretch  a "tempo cursor" walks the region at the speed the tempo asks for, while two overlapping grains read
//                the sample at the key's own pitch around that cursor, each faded in and out by a triangle window. The
//                two windows always add up to exactly one, so the result is never louder than the sample itself.
// With a bar length set, the region is made to last that many bars at the unit's tempo (`period`).
//
// Written fresh for this port. It is not derived from Capicola or from the OP-XY machine's AGPL-licensed code:
// see NOTICE and README.md.

#ifndef TIMESTRETCH_TS_DSP_H
#define TIMESTRETCH_TS_DSP_H

#if defined(_MSC_VER)
#define TS_INLINE static __forceinline
#else
#define TS_INLINE static inline __attribute__((always_inline))
#endif

namespace ts {

typedef unsigned int u32;

enum {
    FRAMES = 128,               // frames of one block, 88,200 a second
    GRAIN = 4096,               // a grain's whole life in output frames (46 ms); a power of two
    GRAIN_HALF = GRAIN / 2,     // the two grains are half a grain apart; also the windows' sum (2^11)
    GRAIN_SHIFT = 11,
    RAMP_IN = 128,              // the fade-in step a frame, Q15: 256 frames (3 ms) from silence to full
    RAMP_OUT = 128,             // the fade-out step after the key is let go or the region ended: 256 frames
    RAMP_CUT = 1024,            // the fade-out step when the unit cuts the voice (choke): 32 frames
    SHORTEST = 64,              // a region shorter than this many frames is not played
    RATE_MOST = 0x7fffffff,     // fastest read: just under Q28 8.0 sample frames an output frame (16 x own speed)
    OWN_SPEED = 1u << 27        // Q28 0.5: a 44.1 kHz sample at its own speed, read at 88.2 kHz (the unit's `step` at pitch 0)
};

enum { MODE_REPITCH = 0, MODE_STRETCH = 1 };
enum { PLAY_GATE = 0, PLAY_ONCE = 1, PLAY_GROUP = 2, PLAY_LOOP = 3 };
enum { BEGINS = 1, ENDS = 2, FRESH = 4, CUT = 8 };   // the same bits as open-field's OP1F_VOICE_...

// Bar lengths the `length` value picks: 0 free (no tempo sync), then 1/4, 1/2, 1, 2, 4, 8 bars of 4/4, in quarter bars.
static const u32 QUARTER_BARS[7] = {0, 1, 2, 4, 8, 16, 32};
enum { LENGTHS = 7 };

// What one block needs to know, filled by the pack from the unit's block (or by the test).
struct In {
    const short* data;          // the drum sound's sample, 16-bit, left and right in turn when stereo; 0: none yet
    u32 stereo;                 // 1 when `data` is stereo
    u32 room;                   // the sample memory's frames (start and end are fractions of it)
    int start, end;             // the key's start and end, Q31 fractions of `room`
    u32 play;                   // PLAY_...
    u32 reverse;                // not 0: play backwards
    int pan;                    // 0 to 0x7fffffff, the middle centred
    int gain;                   // 0 to 0x7fffffff, the middle as loud as the sample (above it is held at that)
    u32 step;                   // the unit's rate for the key's pitch: 2^27 its own speed, twice that an octave up
    int velocity;               // 0 to about 0x7f000000
    u32 events;                 // BEGINS, ENDS, FRESH, CUT
    u32 period;                 // 1/96 of a beat in 44.1 kHz frames, times 2^18 (open-field's level 6 `period`)
    u32 mode;                   // MODE_REPITCH or MODE_STRETCH
    u32 length;                 // 0 to LENGTHS - 1, an index into QUARTER_BARS
};

// A voice's memory: 96 bytes (the recipe asks 128 a voice).
struct Voice {
    u32 sounding;               // a note is playing
    u32 env;                    // the click guard's level, Q15
    u32 falling;                // 0, or the step the level falls by a frame (let go, cut, or the region played out)
    u32 tc_i, tc_f;             // the tempo cursor: frames into the region and a Q32 fraction
    u32 g_i[2], g_f[2];         // the two grains' read places, as the cursor
    u32 phase;                  // where the grains' windows are, 0 to GRAIN - 1
    u32 done;                   // a one-shot region has played out
    u32 cache_len, cache_t, cache_rate;   // the last quotient worked out (it is the costly part)
    u32 seeded;                 // the grains have been placed since the note began
    u32 spare[9];
};

// ---- small pieces ----

TS_INLINE int clamp_q31_positive(int v) { return v < 0 ? 0 : v; }

// q31 x room >> 31 with 32-bit multiplies only. room < 2^21.
TS_INLINE u32 fraction_of(int q31, u32 room) {
    u32 q = (u32)clamp_q31_positive(q31) >> 15;          // Q16, at most 65,535
    u32 hi = room >> 10, lo = room & 1023u;               // hi < 2^11
    return ((q * hi) >> 6) + ((q * lo) >> 16);
}

// The read rate that makes `len` frames last `t` frames (both at 44.1 kHz), as Q28 sample frames an output frame at
// 88.2 kHz: len x 2^27 / t, by shifts and subtractions. Held to RATE_MOST.
TS_INLINE u32 rate_for(u32 len, u32 t) {
    u32 q = 0, r = 0;
    for (int bit = 20; bit >= 0; --bit) {                // len < 2^21: its whole frames first
        r = (r << 1) | ((len >> bit) & 1u);
        q <<= 1;
        if (r >= t) { r -= t; q |= 1u; }
    }
    if (q >= 16u) return (u32)RATE_MOST;                  // len / t of 16 or more (16 x own speed): held
    for (int k = 0; k < 27; ++k) {                       // then 27 bits of fraction; r < t < 2^24, so r << 1 fits
        r <<= 1;
        q <<= 1;
        if (r >= t) { r -= t; q |= 1u; }
    }
    return q > (u32)RATE_MOST ? (u32)RATE_MOST : q;   // q < 16 x 2^27 = 2^31 here
}

// The length `quarter_bars` quarter bars of 4/4 last, in 44.1 kHz frames: a quarter bar is 96 96ths of a beat.
// period >> 10 (< 2^22 down to 20 BPM) times at most 32 x 96 (< 2^12) fits in 32 bits; >> 8 finishes the 2^-18.
TS_INLINE u32 bars_frames(u32 period, u32 quarter_bars) {
    return ((period >> 10) * (quarter_bars * 96u)) >> 8;
}

// a x b / 2^28 for two Q28 rates below 2^31, by 16-bit halves (no 64-bit multiply), held to RATE_MOST.
TS_INLINE u32 rate_times(u32 a, u32 b) {
    u32 ah = a >> 16, al = a & 0xffffu, bh = b >> 16, bl = b & 0xffffu;   // ah, bh < 2^15
    u32 hi = ah * bh;                                    // weighs 2^32: 2^4 after the shift
    if (hi >= ((u32)RATE_MOST >> 4)) return (u32)RATE_MOST;
    u32 r = (hi << 4) + ((ah * bl) >> 12) + ((al * bh) >> 12) + ((al * bl) >> 28);
    return r > (u32)RATE_MOST ? (u32)RATE_MOST : r;
}

// Advance a place (whole frames, Q32 fraction) by a Q28 rate.
TS_INLINE void advance(u32* i, u32* f, u32 rate) {
    u32 add_f = rate << 4, add_i = rate >> 28;
    u32 nf = *f + add_f;
    *i += add_i + (nf < *f ? 1u : 0u);
    *f = nf;
}

// Bring a place back into [0, len): one subtraction or addition is enough, as nothing moves by len or more at once.
TS_INLINE void wrap(u32* i, u32 len) {
    if ((int)*i < 0) *i += len;
    else if (*i >= len) *i -= len;
}

// The sample at logical frame x of the region (0 its first frame as played), channel c; 0 outside it.
TS_INLINE int at(const In* in, u32 first, u32 len, u32 x, u32 c) {
    if (x >= len) return 0;
    u32 frame = in->reverse ? first + len - 1u - x : first + x;
    return in->stereo ? (int)in->data[(frame << 1) + c] : (int)in->data[frame];
}

// Linear read between x and the next frame (looping round to the region's start in loop play), Q14 fraction.
TS_INLINE int read(const In* in, u32 first, u32 len, u32 x, u32 frac, u32 c, u32 loop) {
    u32 next = x + 1u;
    if (next >= len) next = loop ? 0u : x;
    int a = at(in, first, len, x, c), b = at(in, first, len, next, c);
    return a + (((b - a) * (int)(frac >> 18)) >> 14);    // |b - a| < 2^16, frac >> 18 < 2^14: fits
}

// Where, within SEEK frames either side of `want`, a new grain should start so that its waveform carries on the one
// the loud grain plays at `now` (the textbook "waveform similarity" splice): the sum of differences at four points
// SPACING frames apart is smallest. Left channel only; at most 2 x SEEK x 4 reads, once per grain (every 16 blocks).
enum { SEEK = 96, SPACING = 6, POINTS = 4 };
TS_INLINE u32 matched(const In* in, u32 first, u32 len, u32 want, u32 now, u32 loop) {
    if (len < 8u * (u32)SEEK) return want;
    int ref[POINTS];
    for (u32 j = 0; j < (u32)POINTS; ++j) {
        u32 x = now + j * (u32)SPACING;
        if (loop && x >= len) x -= len;
        ref[j] = at(in, first, len, x, 0);
    }
    u32 best = want, least = 0xffffffffu;
    for (u32 o = 0; o < 2u * (u32)SEEK; ++o) {
        u32 x0 = want + o - (u32)SEEK;
        u32 cost = 0;
        for (u32 j = 0; j < (u32)POINTS; ++j) {
            u32 x = x0 + j * (u32)SPACING;
            if (loop) wrap(&x, len);
            int d = at(in, first, len, x, 0) - ref[j];
            cost += (u32)(d < 0 ? -d : d);
        }
        if (cost < least) { least = cost; best = x0; }
    }
    if (loop) wrap(&best, len);
    else if ((int)best < 0) best = 0;
    return best;
}

// ---- one block ----
//
// Fills `out` (FRAMES x 2 words, left and right, signed Q1.31) and answers 1 while the voice sounds, 0 once it is over.
TS_INLINE u32 render(Voice* v, const In* in, int* out) {
    if (in->events & (u32)FRESH) { v->sounding = 0; }
    if (in->events & (u32)BEGINS) {
        v->sounding = 1; v->env = 0; v->falling = 0; v->done = 0;
        v->tc_i = 0; v->tc_f = 0; v->phase = 0; v->seeded = 0;
        v->g_i[0] = v->g_i[1] = 0; v->g_f[0] = v->g_f[1] = 0;
    }
    u32 loop = in->play == (u32)PLAY_LOOP;
    if (in->events & (u32)CUT) v->falling = RAMP_CUT;
    else if ((in->events & (u32)ENDS) && (in->play == (u32)PLAY_GATE || loop) && !v->falling) v->falling = RAMP_OUT;

    // Where the key's region lies in the sample.
    u32 first = 0, len = 0;
    if (in->data != 0 && in->room != 0) {
        u32 room = in->room >= (1u << 21) ? (1u << 21) - 1u : in->room;
        u32 s = fraction_of(in->start, room), e = fraction_of(in->end, room);
        if (e < s) { u32 t = s; s = e; e = t; }
        if (e > room) e = room;
        first = s; len = e - s;
    }
    if (!v->sounding || len < (u32)SHORTEST) {
        for (u32 k = 0; k < 2u * (u32)FRAMES; ++k) out[k] = 0;
        v->sounding = 0;
        return 0;
    }

    // How fast to walk the region: a bar length at this tempo, or the key's own speed.
    u32 step = in->step ? in->step : (u32)OWN_SPEED;
    if (step >= (1u << 30)) step = (1u << 30) - 1u;      // three octaves up at most
    u32 tempo = (u32)OWN_SPEED;                          // free: the sample's own speed
    u32 lengthi = in->length < (u32)LENGTHS ? in->length : 0u;
    if (lengthi != 0 && in->period != 0) {
        u32 t = bars_frames(in->period, QUARTER_BARS[lengthi]);
        if (t != 0) {
            if (t != v->cache_t || len != v->cache_len) { v->cache_rate = rate_for(len, t); v->cache_t = t; v->cache_len = len; }
            tempo = v->cache_rate;
        }
    }
    u32 stretch = in->mode == (u32)MODE_STRETCH;
    // Repitch: tempo and pitch together, tempo x (step / own speed) = tempo x 2 step / 2^28.
    u32 rate = stretch ? tempo : rate_times(tempo, step << 1);

    // Loudness: the key's gain (held at most at its middle), the velocity, the pan.
    int g = in->gain >> 15;                              // 0 to 65,535, the middle 32,768
    if (g > 32767) g = 32767;
    int vel = in->velocity >> 16;
    if (vel <= 0 || vel > 32767) vel = 32767;
    int amp = (g * vel) >> 15;                           // Q15
    int p = in->pan >> 16;                               // 0 to 32,767
    int pl = (32767 - p) << 1, pr = p << 1;
    if (pl > 32767) pl = 32767;
    if (pr > 32767) pr = 32767;
    int amp_l = (amp * pl) >> 15, amp_r = (amp * pr) >> 15;

    // Grains are placed so that each is centred on the tempo cursor at its loudest: started (GRAIN/2) x
    // (tempo - pitch) frames from it. Skipped when that offset is not small beside the region.
    int drift = (int)tempo - (int)step;                  // Q28, both below 2^31
    int off_i = drift >> 17;                             // frames: GRAIN_HALF x drift / 2^28
    u32 off_f = (u32)drift << 15;
    int mag = off_i < 0 ? -off_i : off_i;
    if ((u32)mag >= (len >> 2)) { off_i = 0; off_f = 0; }

    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        int sl = 0, sr = 0;
        if (!v->done) {
            if (stretch) {
                for (u32 n = 0; n < 2u; ++n) {
                    u32 ph = (v->phase + n * (u32)GRAIN_HALF) & ((u32)GRAIN - 1u);
                    if (ph == 0 || !v->seeded) {          // this grain begins again at the cursor
                        u32 gi = v->tc_i, gf = v->tc_f;
                        if (ph == 0) {                    // a fresh grain, silent now: placed to be on the cursor at its loudest
                            gi += (u32)off_i; gf += off_f;
                            if (gf < v->tc_f) ++gi;
                        }
                        if (loop) wrap(&gi, len);
                        else if ((int)gi < 0) { gi = 0; gf = 0; }
                        if (v->seeded) { gi = matched(in, first, len, gi, v->g_i[n ^ 1u], loop); gf = v->g_f[n ^ 1u]; }
                        v->g_i[n] = gi; v->g_f[n] = gf;
                    }
                    int w = (int)(ph < (u32)GRAIN_HALF ? ph : (u32)GRAIN - ph);   // 0 to 2048, the two add to 2048
                    int a = read(in, first, len, v->g_i[n], v->g_f[n], 0, loop);
                    int b = in->stereo ? read(in, first, len, v->g_i[n], v->g_f[n], 1, loop) : a;
                    sl += a * w; sr += b * w;            // < 2^15 x 2^11 each, < 2^27 summed
                    advance(&v->g_i[n], &v->g_f[n], step);
                    if (loop) wrap(&v->g_i[n], len);
                }
                v->seeded = 1;
                sl >>= GRAIN_SHIFT; sr >>= GRAIN_SHIFT;
                v->phase = (v->phase + 1u) & ((u32)GRAIN - 1u);
                advance(&v->tc_i, &v->tc_f, tempo);
            } else {
                sl = read(in, first, len, v->tc_i, v->tc_f, 0, loop);
                sr = in->stereo ? read(in, first, len, v->tc_i, v->tc_f, 1, loop) : sl;
                advance(&v->tc_i, &v->tc_f, rate);
            }
            if (v->tc_i >= len) {
                if (loop) v->tc_i -= len;
                else { v->done = 1; if (!v->falling) v->falling = RAMP_OUT; }
            }
        }
        // The click guard: up after a note begins, down when it is let go, cut or played out.
        if (v->falling) v->env = v->env > v->falling ? v->env - v->falling : 0u;
        else if (v->env < 32767u) v->env = v->env + (u32)RAMP_IN > 32767u ? 32767u : v->env + (u32)RAMP_IN;
        int e = (int)v->env;
        out[2u * k] = (sl * ((amp_l * e) >> 15)) << 1;  // |s| < 2^15 x Q15 < 2^30, << 1: Q1.31 below full scale
        out[2u * k + 1u] = (sr * ((amp_r * e) >> 15)) << 1;
    }
    if (v->falling && v->env == 0) v->sounding = 0;
    return v->sounding;
}

}  // namespace ts

#endif
