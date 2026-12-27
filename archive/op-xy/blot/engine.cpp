// Blot for the OP-XY: the sound of "blot" by pcppcp, a TB-303 style synth from op1r
// (github.com/pcppcp/op1r-src, synth_sdk/plugins/blot), by way of our OP-1 Field
// port (archive/op-1-field/blot/blot_dsp.h). A saw or square into a resonant
// four-pole low-pass whose stages load each other, a feedback high-pass that keeps
// the bass under the resonance, a decaying filter envelope, accent and drive.
//
// The filter is the TB-303 mode of Open303's TeeBeeFilter (Robin Schmidt, MIT
// License, (c) 2009 Robin Schmidt, rs-met.com): the coefficients b0 (rational) and
// k (polynomial) of the cutoff, the stage updates, the 150 Hz feedback high-pass
// and the gain g. blot added a soft clip in the feedback, 32-bit states and the
// output stage:
//   y0 = in - hp(k y4);  y1 += 2 b0 (y0 - y1 + y2);  y2 += b0 (y1 - 2 y2 + y3);
//   y3 += b0 (y2 - 2 y3 + y4);  y4 += b0 (y3 - 2 y4)
//
// What this port changed (marked "OP-XY port" below): blot ran at 88.2 kHz and the
// OP-XY runs at 44.1 kHz, so the tables are worked out again for 44.1 kHz from the
// same Open303 formulas (tools/make_panel.py); the filter rings at the same
// frequencies as blot's across the cutoff's range. Accent is a control (lock it
// on the steps to accent) instead of a velocity threshold, and the output is the
// OP-XY's 32-bit words at half scale.
//
// Copyright (C) 2026 pcppcp. Port: Copyright (C) 2026 Callum (kingof9x) and Claude.
// GPL-3.0-or-later (see README.md and vendor/NOTICE).
#include "core.h"
#include "tables.h"
#include <opxy_generated/blot/parameters.hpp>

namespace blot {
using opxy::i32;
using opxy::u32;

const i32 hp_c = 1371;                // feedback high-pass, Q16: c / (1 + c), c = 2 pi 150 Hz / 44100 (OP-XY port)
const i32 r_max = 32440;              // resonance cap, Q15 (0.99)
const i32 state_max = 1 << 24;        // bound for the ladder and high-pass states: 16x full scale
const unsigned group = 4;             // OP-XY port: coefficients every 4 samples (blot's 8 at 88.2 kHz)
const unsigned groups = opxy::block_frames / group;

static inline i32 clip(i32 x, i32 m) { return x > m ? m : (x < -m ? -m : x); }
// x - x^3 / 3 on +-32767: +-21845 at the ends, slope 0 there.
static inline i32 soft(i32 x) {
    x = clip(x, 32767);
    const i32 x2 = (x * x) >> 15;
    return x - ((((x2 * x) >> 15) * 10923) >> 15);
}
// d c / 65536 for a 32-bit d and a 16-bit unsigned c, exact (floor), in two 16-bit products.
static inline i32 mq16(i32 d, u32 c) {
    return (d >> 16) * static_cast<i32>(c) + static_cast<i32>(((static_cast<u32>(d) & 0xFFFFu) * c) >> 16);
}
// Unsigned division by shifts: twice a block, never in the sample loop.
static inline u32 divide(u32 n, u32 d) {
    if (!d) return 0xffffffffu;
    u32 q = 0, r = 0;
    for (int b = 31; b >= 0; --b) {
        r = (r << 1) | ((n >> b) & 1u);
        if (r >= d) { r -= d; q |= 1u << b; }
    }
    return q;
}
static inline i32 q15(opxy::parameters::NormalizedValue value) {
    const i32 word = value.toQ31();
    return word < 0 ? 0 : word >> 16;
}
static inline i32 lookup17(const opxy::i16* table, i32 knob) {
    const i32 index = knob >> 11, fraction = knob & 2047;
    return table[index] + (((table[index < 16 ? index + 1 : 16] - table[index]) * fraction) >> 11);
}

// q / di in Q15 (rinv = 2^29 / (di >> sh) of the block's first increment), capped at 32767.
static inline i32 fraction_of(u32 q, int sh, u32 rinv) {
    u32 a = q >> sh;
    if (a > 65535u) a = 65535u;
    const u32 t = (a * rinv) >> 14;
    return t > 32767u ? 32767 : static_cast<i32>(t);
}
// A saw at phase q with both polyBLEP halves, branch-free: after a wrap + (1 - q / di)^2,
// before one - (1 - (2^32 - q) / di)^2; away from a wrap both terms are 0.
static inline i32 saw(u32 q, int sh, u32 rinv) {
    i32 x = static_cast<i32>(q ^ 0x80000000u) >> 16;
    const i32 e = 32768 - fraction_of(q, sh, rinv), t = 32768 - fraction_of(0u - q, sh, rinv);
    x += ((e * e) >> 15) - ((t * t) >> 15);
    return clip(x, 32767);
}

inline void initialize(Voice& voice, Shared&, u32) { voice = Voice(); }
// A note starts the filter envelope again; the oscillator and the filter carry on, so slides stay smooth.
inline void start(Voice& voice, Shared&, u32) { voice.env = 1 << 24; }
inline void destroy(Voice&, Shared&, u32) {}

inline void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters, opxy::Pitch pitch) {
    const params::Values controls{parameters};
    // OP-XY port: accent is a control, 0 to full, on every note it is set for.
    const i32 acc = q15(controls.accent());

    // Per block: cutoff and env mod in Q12 octaves, resonance, decay step, waveform, gains.
    const i32 base = (q15(controls.cutoff()) * (9 * 4096)) >> 15;                     // 30 Hz .. 15 kHz
    const i32 em = ((q15(controls.envmod()) * (5 * 4096)) >> 15) + ((acc * (2 * 4096)) >> 15);
    i32 r = lookup17(resonance_table, q15(controls.reso()));
    if (r > r_max) r = r_max;
    i32 tau = lookup17(decay_ms_table, q15(controls.decay()));
    tau += ((30 + ((tau * 5) >> 4) - tau) * acc) >> 15;                               // an accent decays faster: 42 .. 230 ms
    const i32 dstep = static_cast<i32>(divide(1342177280u, static_cast<u32>(882 * tau)));   // 4 / (44.1 tau) a group, Q24
    const i32 wave = q15(controls.wave());                                            // saw .. square, Q15
    const i32 drive = 4096 + (q15(controls.drive()) >> 2);                            // 1x .. 3x, Q12
    const i32 gain = 19661 + ((acc * 13106) >> 15);                                   // 0.6, accent up to 1.0

    // The polyBLEP fraction t = p / inc in Q15 without a per-sample division: rinv from this block's first increment.
    const u32 inc0 = pitch[0] < 16384u ? 16384u : pitch[0];
    int sh = 0;
    while ((inc0 >> sh) >= 32768u) sh++;
    const u32 rinv = divide(1u << 29, inc0 >> sh);                                    // 16384 .. 32768
    // From 2 inc0 away from a wrap both polyBLEP terms are 0: the plain saw will do (blot's fast path).
    const u32 clear = inc0 < (1u << 28) ? (2 * inc0 > 65536u ? 2 * inc0 : 65536u) : 0xffffffffu;

    u32 phase = voice.phase;
    i32 y1 = clip(voice.y[0], state_max), y2 = clip(voice.y[1], state_max), y3 = clip(voice.y[2], state_max), y4 = clip(voice.y[3], state_max);
    i32 hp = clip(voice.hp, state_max);
    i32 env = voice.env < 0 ? 0 : (voice.env > (1 << 24) ? 1 << 24 : voice.env);
    for (unsigned j = 0; j < groups; ++j) {
        // The envelope and the coefficients, every group.
        env -= (env >> 12) * (dstep >> 4) >> 8;
        i32 o = base + ((env >> 9) * em >> 15);                                       // env Q15 x em (<= 7 octaves)
        if (o > (cutoff_points - 1) * 512 - 1) o = (cutoff_points - 1) * 512 - 1;
        const i32 i = o >> 9, f = o & 511;
        const i32 kp = feedback_table[i] + (((feedback_table[i + 1] - feedback_table[i]) * f) >> 9);   // Q8
        const u32 c1 = static_cast<u32>(stage_table[i] + (((stage_table[i + 1] - stage_table[i]) * f) >> 9)), c2 = 2 * c1;
        const i32 kq = (kp * r) >> 15;                                                // k = kp r
        i32 g = (kp * 15421) >> 14;                                                   // kp / 17, Q12
        g = (((g - 4096) * r) >> 15) + 4096;                                          // (g - 1) r + 1
        g = (g * (32768 + r)) >> 15;                                                  // x (1 + r)
        g = (g * drive) >> 12;
        const i32 gg = g > 65535 ? 65535 : g;
        for (unsigned n = j * group; n < (j + 1) * group; ++n) {
            phase += pitch[n];
            i32 osc = phase - clear < 0u - 2 * clear ? static_cast<i32>(phase ^ 0x80000000u) >> 16 : saw(phase, sh, rinv);
            if (wave) {                                                               // saw .. square
                const u32 second = phase + 0x80000000u;
                const i32 other = second - clear < 0u - 2 * clear ? static_cast<i32>(second ^ 0x80000000u) >> 16 : saw(second, sh, rinv);
                osc -= (other * wave) >> 15;
            }
            const i32 in = (osc >> 1) * 32;                                           // +-16383, 1.0 = 2^20 in a state
            // Feedback k y4 (in Q20: 16-bit units << 5), high-passed, soft clipped at +-2.0.
            const i32 s4 = clip(y4 >> 5, 65535);
            const i32 fb = ((s4 * kq) >> 3) - hp;
            hp += mq16(fb, hp_c);
            const i32 u = in - soft(clip(fb >> 6, 32767)) * 64;
            y1 += mq16(u - y1 + y2, c2);
            y2 += mq16(y1 - 2 * y2 + y3, c1);
            y3 += mq16(y2 - 2 * y3 + y4, c1);
            y4 += mq16(y3 - 2 * y4, c1);
            // Output: g y4 (the filter's 2 g y4 at half level) x drive, soft clipped.
            const i32 v = clip(y4 >> 5, 32767);
            i32 q = soft((v * gg) >> 12);
            q = clip(q + (q >> 1), 32767);                                            // soft() peaks at +-21846
            output[n] = ((q * gain) >> 15) * 32768;                                   // OP-XY port: at most half scale
        }
    }
    voice.phase = phase;
    voice.y[0] = y1; voice.y[1] = y2; voice.y[2] = y3; voice.y[3] = y4;
    voice.hp = hp;
    voice.env = env;
}
}
