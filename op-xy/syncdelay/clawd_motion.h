#pragma once
// How Clawd moves on a note, shared by the Clawd screens (a copy of op-xy/tools/clawd_motion.h).
//
// The timing follows the Claude mascot's own animations as rebuilt by Ayotomiwa
// Wale-Durojaye (Codrops, "Reverse-engineering Claude AI's mascot animations with
// SVG and GSAP"): the mascot is rectangles; its feet stay planted while the body
// leans about 3 degrees and shifts 3 px, easing out over about 0.4 s; a hop is a
// short squash that eases in, a rise that eases out, and a fall that eases in.
// Here the legs are still artwork behind the body, so a dip hides more of them and
// a rise shows more: squash and stretch without reshaping anything.
#include <opxy/ui/Drawing.hpp>

namespace clawd {
using opxy::i32;

// Ease in and out over 0..1024 (GSAP's power2.in and power2.out), Q10.
static inline i32 ease_in(i32 u) { return u * u >> 10; }
static inline i32 ease_out(i32 u) { return 1024 - ((1024 - u) * (1024 - u) >> 10); }

// The hop, Q10 px (down is positive), `since` Q10 seconds after the note:
// 3 px down in 0.05 s, up to 5 px above rest in 0.1 s, back down in 0.2 s.
static inline i32 hop(i32 since) {
    if (since < 0 || since >= 359) return 0;
    if (since < 51) return 3 * ease_in(since * 1024 / 51);
    if (since < 154) return 3072 - 8 * ease_out((since - 51) * 1024 / 103);
    return -5120 + 5 * ease_in((since - 154) * 1024 / 205);
}

// The lean: it follows its target (-1024 left, 1024 right, 0 upright), closing
// most of the distance in the first tenth of a second, like power2.out.
struct Lean {
    i32 amount;   // Q10, -1024..1024
    i32 hold;     // Q10 seconds the pose is still held
    void to(i32 direction) { target_ = direction; hold = 461; }
    void step(i32 dt) {
        if (hold > 0) hold -= dt;
        if (hold <= 0) target_ = 0;
        i32 share = dt * 12;                       // 1024 / 85: the distance closed, Q10
        if (share > 1024) share = 1024;
        const i32 move = (target_ - amount) * share / 1024;
        amount = move ? amount + move : target_;   // and it lands exactly
    }
    bool resting() const { return amount == 0 && target_ == 0; }
    i32 target_;
};

// The body's place and turn for a lean and a hop: 3 px across, 3 degrees, about its feet.
struct Pose { i32 x, y; opxy::draw::Turn turn; };
static inline Pose pose(i32 feet_x, i32 feet_y, const Lean& lean, i32 since_note) {
    const Pose p = {feet_x * 1024 + lean.amount * 3, feet_y * 1024 + hop(since_note),
                    opxy::draw::rotation(lean.amount * 30 / 1024)};
    return p;
}
}
