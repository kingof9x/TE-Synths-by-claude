// 808 Bass: a sine bass in the manner of a long 808 kick played as a note, two
// octaves under the key. The
// pitch starts above the note and drops onto it (the punch), the level decays
// like a drum, and a soft clip and a one-pole filter shape the tone. A click and
// an octave-down sine can be mixed in. Integers only, no division.
//
// Ported from our 808 bass for the OP-1 (op-1/ in this repository,
// plugins/bass808): the same steps, at the OP-XY's 44.1 kHz.
#include "core.h"
#include "tables.h"
#include <opxy_generated/bass808/parameters.hpp>

namespace bass808 {
using opxy::i32;
using opxy::u32;

// A knob (Q15) through a 17-point table.
static inline i32 lookup(const opxy::u16* table, i32 knob) {
    const i32 index = knob >> 11, fraction = knob & 2047;
    const i32 low = table[index], high = table[index < 16 ? index + 1 : 16];
    return low + ((high - low) * fraction >> 11);
}
static inline i32 sine(u32 phase) {
    const u32 index = phase >> 22;
    const i32 fraction = static_cast<i32>(phase >> 7 & 32767);
    return sine_table[index] + ((sine_table[index + 1] - sine_table[index]) * fraction >> 15);
}
static inline i32 q15(opxy::parameters::NormalizedValue value) {
    const i32 word = value.toQ31();
    return word < 0 ? 0 : word >> 16;
}

inline void initialize(Voice& voice, Shared&, u32) { voice = Voice(); }
inline void start(Voice& voice, Shared&, u32 owner) {
    voice.phase = voice.sub_phase = 0;      // the sine starts at its zero crossing: no click of its own
    voice.amp = 1 << 30;
    voice.pitch_env = voice.click_env = 32767;
    voice.low = 0;
    voice.seed = 0xACE1u + owner;
}
inline void destroy(Voice&, Shared&, u32) {}

inline void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters, opxy::Pitch pitch) {
    const params::Values controls{parameters};
    const i32 depth = q15(controls.punch()) * 12288 >> 15;              // up to 3x more frequency, Q12
    const i32 punch_step = lookup(punch_steps, q15(controls.time()));
    const i32 decay_step = lookup(decay_steps, q15(controls.decay()));
    const i32 drive = 6144 + (q15(controls.drive()) * 34816 >> 15);     // 1.5x to 10x, Q12
    const i32 bright = q15(controls.tone()) >> 8;
    i32 tone = 1200 + bright * bright;                                  // the one-pole's coefficient, Q15
    if (tone > 32767) tone = 32767;
    const i32 click = 5000 + (q15(controls.click()) * 27767 >> 15), sub = q15(controls.sub());
    const i32 floor = q15(controls.hold()) << 15;                       // the level a held note settles at, Q30
    // Room for the sub and the click: 1 / (1 + sub + click / 2), Q15.
    const i32 extra = sub + (click >> 1);
    const i32 room = room_table[extra >> 12] + ((room_table[(extra >> 12) + 1] - room_table[extra >> 12]) * (extra & 4095) >> 12);

    u32 phase = voice.phase, sub_phase = voice.sub_phase, seed = voice.seed;
    i32 amp = voice.amp, low = voice.low, pitch_env = voice.pitch_env, click_env = voice.click_env;
    for (unsigned step = 0; step < opxy::block_frames / 8; ++step) {
        // Envelopes move every 8 samples.
        amp -= ((amp - floor) >> 16) * decay_step >> 4;
        pitch_env -= pitch_env * punch_step >> 16;
        click_env -= click_env * 9000 >> 16;                            // about 1.3 ms
        const u32 bend = static_cast<u32>(4096 + (depth * pitch_env >> 15));   // the pitch's multiplier, Q12
        const i32 level = (amp >> 15) * room >> 15;
        const i32 click_level = click * click_env >> 15;
        for (unsigned i = step * 8; i < step * 8 + 8; ++i) {
            u32 increment = pitch[i] >> 2;                          // two octaves under the key
            if (increment > (1u << 28)) increment = 1u << 28;
            increment = (increment >> 12) * bend;
            phase += increment;
            i32 sample = sine(phase);
            if (sub) {
                sub_phase += increment >> 1;
                sample += sine(sub_phase) * sub >> 15;
            }
            if (click_level > 64) {
                seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);    // 16-bit noise
                sample += (static_cast<i32>(seed & 0xffffu) - 32768) * click_level >> 15;
            }
            i32 x = sample * level >> 15;
            x = x * drive >> 12;
            x = x > 32767 ? 32767 : x < -32767 ? -32767 : x;
            x -= (((x * x >> 15) * x >> 15) * 10923) >> 15;             // soft clip, x - x^3 / 3: +-21845 at the ends
            x += x >> 1;
            low += (x - low) * tone >> 15;
            output[i] = low * 32768;                                    // at most half scale
        }
    }
    voice.phase = phase; voice.sub_phase = sub_phase; voice.seed = seed;
    voice.amp = amp; voice.low = low; voice.pitch_env = pitch_env; voice.click_env = click_env;
}
}
