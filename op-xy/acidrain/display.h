#pragma once
#include <opxy/page_header.hpp>
#include "display_tables.h"
#include "clawd_motion.h"
#include "rain.h"

namespace acidrain {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
using Frame = opxy::draw::Frame<0, 0, screen::node_count, 16, screen::palette_count>;

// A note on the water: where it landed (px), its age (Q10 s, negative when
// none) and whether it was accented.
struct Ring { opxy::i32 x, age; opxy::u32 accent; };

struct DisplayState {
    opxy::draw::PageHeader header;
    opxy::draw::NoteTracker notes;
    opxy::u32 started, track, serial;
    opxy::u32 clock;           // Q10 s of rain so far: the blink's clock
    opxy::i32 since_note;      // Q10 s since the last note start: the humidity's clock, and Clawd's dip
    opxy::i32 since_accent;    // Q10 s since the last accented note
    opxy::i32 wet;             // how hard it rains, Q10
    opxy::u32 side;            // which side the lightning strikes
    clawd::Lean lean;          // Clawd's lean toward the last note
    Rain rain;
    Ring rings[screen::ring_count];
    opxy::u32 next_ring;
    opxy::u8 drop_row[screen::drop_count], drop_time[screen::drop_count];  // each drop's row, and Q10 s on it
};
}
