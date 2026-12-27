#pragma once
#include <opxy/audio.hpp>

namespace acidrain {
// Audio inside the voice is Q24 (1.0 = 1 << 24), so the resonant ladder has
// 128x headroom; tests/sound.cpp proves the corners stay inside it.
struct Voice {
    opxy::u32 phase;                 // free-running saw phase
    opxy::i32 offset;                // slide: the glide's distance from the played pitch, as an increment
    opxy::i32 y1, y2, y3, y4;        // TB-303 ladder stages
    opxy::i32 feedback_low, pre_low; // 150 Hz feedback and 44 Hz input highpasses (their lowpass halves)
    opxy::i32 hx1, hx2, hy1, hy2;    // the merged output highpass
    opxy::i32 body_low;              // the band under 150 Hz, for resonance body compensation
    opxy::u32 sub_phase;             // the octave sub's phase
    opxy::i32 envelope;              // filter envelope, Q31
    opxy::i32 sweep;                 // its 15 ms smoothed copy while accented: the accent sweep, Q31
    opxy::i32 amp;                   // amp envelope, Q31
    opxy::i32 gate;                  // 1 until a slide closes the voice, Q31
    opxy::i32 b0x2, feedback, level; // last block's coefficients, the start of this block's ramps
    opxy::u32 age;                   // blocks rendered
    opxy::u32 lane;                  // this note's lane: the bits below
};
// A note's lane: accented, slid into, or fallen silent.
const opxy::u32 lane_accent = 1, lane_slide = 2, lane_quiet = 16;

// State every voice shares. It spans every track that plays the machine, so
// slides follow one line reliably only on one track (README).
struct Shared {
    opxy::u32 increment;       // the newest note's last increment, where a slide starts
    opxy::i32 envelope;        // and its filter envelope, which a slide carries on
    opxy::u32 ticker;          // the newest note's owner
    opxy::u32 previous;        // the note before it
    opxy::u32 cut;             // a note a slide has replaced: it closes, as on a monophonic 303
    opxy::i32 build;           // accent build-up over consecutive accents (Open303's accent RC), Q31
};
}
