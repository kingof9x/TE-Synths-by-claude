// Stretch: one sample played as a loop that follows the project's tempo.
//
// The loop runs at (project tempo / the sample's own tempo) times its recorded
// speed. In stretch mode the tempo changes only the speed and the key only the
// pitch: two overlapping grains of 46 ms, with raised-cosine windows, follow a
// play position that moves at the stretched speed, and each grain reads the sample
// at the note's pitch. In repitch mode one read head does both, like tape: faster
// is higher. Middle C plays the sample at its own pitch.
//
// Ported from our timestretch for the OP-1 (plugins/timestretch), which works the
// same way at that machine's 88.2 kHz. No division and no 64-bit arithmetic: the
// OP-XY's audio processor has neither in hardware.
#include "core.h"
#include "tables.h"

namespace stretch {
using opxy::i32;
using opxy::u32;

const u32 grain_step = 1u << 21;     // window phase a sample: a grain is 2048 samples, 46 ms
const i32 least_span = 1024;         // the shortest loop, frames
const u32 middle_c = 43152;          // 2^40 / the phase step of middle C (25,480,134), for a Q16 ratio
const u32 fastest = 8u << 16;        // the fastest a head reads: 8 frames a sample

// a * b >> 16 for a, b below 2^20, without a 64-bit product.
static inline u32 times_q16(u32 a, u32 b) { return (a >> 16) * b + (((a & 0xffffu) * (b >> 4)) >> 12); }
// x * r >> 12 for x below 2^20 and r up to 2^15.
static inline u32 times_q12(u32 x, u32 r) { return (x >> 12) * r + (((x & 0xfffu) * r) >> 12); }

// 2^(cents / 1200), Q16, for -4800..4800 cents: whole semitones from the SDK's table, the rest a quadratic.
static inline u32 cents_ratio(i32 cents) {
    cents = cents < -4800 ? -4800 : cents > 4800 ? 4800 : cents;
    i32 whole = (cents * 5243) >> 19;              // cents / 100, about
    i32 rest = cents - whole * 100;
    if (rest < 0) { --whole; rest += 100; }
    if (rest >= 100) { ++whole; rest -= 100; }
    const u32 fine = 65536u + ((static_cast<u32>(rest) * 9691u) >> 8) + ((static_cast<u32>(rest * rest) * 715u) >> 16);
    return times_q16(opxy::tone_ratio_q16(whole), fine);
}

static inline i32 control(i32 parameter) { return parameter < 0 ? 0 : parameter >> 16; }   // Q15
static inline i32 semitones(i32 parameter) { return ((control(parameter) - 16384) * 48 + (control(parameter) >= 16384 ? 16384 : -16384)) >> 15; }
static inline u32 own_bpm(i32 parameter) { return 40u + static_cast<u32>((control(parameter) * 200 + 16383) >> 15); }
static inline bool second(i32 parameter) { return parameter > 0x40000000; }                  // a two-way switch

void initialize(Voice& voice, const opxy::SampleView& sample) {
    voice = Voice();
    voice.sample = sample;
    // rate * 65536 / 44100, as a product: 65536 / 44100 is 48696 / 32768.
    voice.rate_q16 = sample.rate == 44100u || !sample.rate ? 65536u : ((sample.rate > 96000u ? 96000u : sample.rate) >> 1) * 48696u >> 14;
}
void start(Voice& voice) { voice.fresh = voice.on = 1; }

// One channel of the sample at frame i and a 16-bit fraction, between its two neighbours.
static inline i32 read(const opxy::SampleView& s, i32 i, u32 fraction, u32 channel) {
    const i32 last = static_cast<i32>(s.frames) - 2;
    i = i < 0 ? 0 : i > last ? last : i;
    const opxy::i16* d = s.data + static_cast<u32>(i) * s.channels + channel;
    return d[0] + (((d[s.channels] - d[0]) * static_cast<i32>(fraction >> 1)) >> 15);
}

void render_sample(Voice& v, const opxy::SampleBlock& block) {
    const u32 out_channels = block.output_channels == 2 ? 2 : 1;
    const opxy::SampleView& s = v.sample;
    const u32 region_end = block.region.end < s.frames ? block.region.end : s.frames;
    if (!v.on || !s.data || s.frames < 2 || region_end <= block.region.begin || region_end - block.region.begin < 64) {
        for (unsigned i = 0; i < opxy::block_frames * out_channels; ++i) block.output[i] = 0;
        return;
    }
    // The loop [a, b): the start and end controls, within the sample's own outer markers.
    const i32 length = static_cast<i32>(region_end - block.region.begin);
    i32 from = block.slicing ? 0 : ((length >> 5) * control(block.parameters[0])) >> 10;
    i32 to = block.slicing ? length : ((length >> 5) * (control(block.parameters[1]) + 1)) >> 10;
    if (to < from) { const i32 t = from; from = to; to = t; }
    const i32 least = length < least_span ? length : least_span;
    if (to - from < least) { to = from + least; if (to > length) { to = length; from = to - least; } }
    const i32 a = static_cast<i32>(block.region.begin) + from, b = static_cast<i32>(block.region.begin) + to;
    const bool once = block.slicing || second(block.parameters[4]);
    const bool reverse = !block.slicing && (second(block.parameters[5]) != block.region.reverse);
    const bool stretched = !second(block.parameters[6]);

    // Speeds, as Q16 frames of the sample a sample of output: the note with the pitch control and the
    // sample's tuning, and the tempo ratio.
    const u32 step = block.pitch[0] > (1u << 28) ? (1u << 28) : block.pitch[0];
    u32 note = (((step + 2048u) >> 12) * middle_c) >> 12;
    note = times_q16(note > fastest ? fastest : note, v.rate_q16);
    note = times_q16(note > fastest ? fastest : note, cents_ratio(semitones(block.parameters[2]) * 100 + block.region.pitch_cents));
    if (note > fastest) note = fastest;
    u32 ratio = 4096;                                // project tempo / the sample's tempo, Q12
    if (block.transport.bpm_x10 >= 200 && block.transport.bpm_x10 <= 3000) {
        ratio = (block.transport.bpm_x10 * tempo_reciprocal[own_bpm(block.parameters[3]) - 40u]) >> 12;
        ratio = ratio < 512 ? 512 : ratio > 32768 ? 32768 : ratio;
    }
    const u32 advance = times_q12(stretched ? v.rate_q16 : note, ratio);
    // The sample's gain, Q14 (up to four times), onto a half-scale output.
    const u32 level = block.region.level >> 13 > 65535u ? 65535u : block.region.level >> 13;
    const u32 right = s.channels == 2 ? 1 : 0;

    if (v.fresh) {
        v.fresh = 0;
        v.play = reverse ? b - 1 : a;
        v.play_fraction = 0;
        v.grain[0] = v.grain[1] = v.play;
        v.grain_fraction[0] = v.grain_fraction[1] = 0;
        v.window = 0;
        v.ending = 0;
        v.done[0] = 0;
        v.done[1] = 1;                               // grain 1 comes in half a window on
    }
    i32 play = v.play;
    u32 fraction = v.play_fraction;
    if (play < a) play = a;
    if (play >= b) play = b - 1;
    i32* out = block.output;
    for (unsigned n = 0; n < opxy::block_frames; ++n) {
        i32 left = 0, other = 0;
        if (stretched) {
            // The play position moves on; a grain starts again from it each time its window closes.
            fraction += advance;
            if (reverse) { play -= static_cast<i32>(fraction >> 16); if (play < a) { if (once) v.ending = 1; else play += b - a; } }
            else { play += static_cast<i32>(fraction >> 16); if (play >= b) { if (once) v.ending = 1; else play -= b - a; } }
            fraction &= 0xffffu;
            if (play < a) play = a;
            if (play >= b) play = b - 1;
            const u32 next = v.window + grain_step;
            if (next < v.window) { if (v.ending) v.done[0] = 1; else { v.grain[0] = play; v.grain_fraction[0] = fraction; v.done[0] = 0; } }
            else if ((next ^ v.window) & 0x80000000u) { if (v.ending) v.done[1] = 1; else { v.grain[1] = play; v.grain_fraction[1] = fraction; v.done[1] = 0; } }
            v.window = next;
            const i32 c = sine_table[((v.window >> 22) + 256) & 1023] >> 1;      // half the cosine, Q15
            for (unsigned g = 0; g < 2; ++g) {
                if (v.done[g]) continue;
                const i32 weight = g ? 16384 + c : 16384 - c;
                left += read(s, v.grain[g], v.grain_fraction[g], 0) * weight >> 15;
                if (out_channels == 2) other += read(s, v.grain[g], v.grain_fraction[g], right) * weight >> 15;
                v.grain_fraction[g] += note;
                if (reverse) v.grain[g] -= static_cast<i32>(v.grain_fraction[g] >> 16); else v.grain[g] += static_cast<i32>(v.grain_fraction[g] >> 16);
                v.grain_fraction[g] &= 0xffffu;
            }
        } else if (!v.ending) {
            // One read head, with a 64-frame fade at the loop's ends.
            i32 edge = play - a < b - 1 - play ? play - a : b - 1 - play;
            edge = edge < 0 ? 0 : edge > 64 ? 64 : edge;
            left = read(s, play, fraction, 0) * edge >> 6;
            if (out_channels == 2) other = read(s, play, fraction, right) * edge >> 6;
            fraction += advance;
            if (reverse) { play -= static_cast<i32>(fraction >> 16); if (play < a) { if (once) v.ending = 1; else play += b - a; } }
            else { play += static_cast<i32>(fraction >> 16); if (play >= b) { if (once) v.ending = 1; else play -= b - a; } }
            fraction &= 0xffffu;
            if (play < a) play = a;
            if (play >= b) play = b - 1;
        }
        // 16 bits times the Q14 gain, held within half scale.
        const i32 limit = (1 << 29) - 1;
        i32 y = left * static_cast<i32>(level);
        y = y > limit ? limit : y < -limit ? -limit : y;
        *out++ = y * 2;
        if (out_channels == 2) {
            y = other * static_cast<i32>(level);
            y = y > limit ? limit : y < -limit ? -limit : y;
            *out++ = y * 2;
        }
    }
    if (v.ending && (!stretched || (v.done[0] && v.done[1]))) v.on = 0;
    v.play = play;
    v.play_fraction = fraction;
}
}
