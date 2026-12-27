#pragma once
// Shared by the tempo effects' pages (a copy of op-xy/tools/fx_page.h): what the
// sound last told the page (fx_xy.h sends it), kept between snapshots.
#include <opxy/ui/Drawing.hpp>

namespace fxpage {
using opxy::i32;
using opxy::u32;

struct Heard {
    u32 tick, count, value, level;   // as fx_xy.h's words
    u32 known;                       // a snapshot has arrived
};

// Takes a fresh snapshot if there is one. Returns how far the count moved (0 on the first).
template <class Input> static inline u32 read(Heard& heard, const Input& input) {
    if (input.audio.words.size() < 4) return 0;
    const u32* const words = input.audio.words.data();
    const u32 moved = heard.known ? words[1] - heard.count : 0;
    heard.tick = words[0]; heard.count = words[1]; heard.value = words[2]; heard.level = words[3];
    heard.known = 1;
    return moved;
}

// Frames as Q10 seconds (1024 / 44100), for up to 5 s.
static inline i32 seconds(u32 frames) { return static_cast<i32>((frames * 761u) >> 15); }

// A control word as 0 .. 32767.
static inline i32 knob(i32 word) { return word < 0 ? 0 : word >> 16; }

// The times of the last four hits, as Q10 seconds ago; `far` and beyond is long ago.
struct Hits {
    static const i32 far = 30 * 1024;
    i32 age[4];
    u32 next;
    void clear() { for (u32 i = 0; i < 4; ++i) age[i] = far; next = 0; }
    void pass(i32 dt) { for (u32 i = 0; i < 4; ++i) age[i] = age[i] + dt < far ? age[i] + dt : far; }
    void hit() { age[next] = 0; next = (next + 1) & 3; }
    i32 latest() const { i32 best = far; for (u32 i = 0; i < 4; ++i) if (age[i] < best) best = age[i]; return best; }
};
}
