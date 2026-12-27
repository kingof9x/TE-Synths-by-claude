#pragma once
#include <opxy/ui/MachineScreen.hpp>
#include <opxy/ui/Drawing.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace acidseq {
// Matches resources.display: plain nodes and text slots, no drawn paths.
using Frame = opxy::draw::Frame<0, 0, screen::node_count, screen::text_count, screen::palette_count>;

struct DisplayState {
    opxy::u32 started;
    opxy::u32 key;                 // the key shown
    opxy::u32 serial;              // the player's step count when Clawd last moved
    opxy::i32 since;               // Q10 s since then
    opxy::i32 base, stand;         // the step at Clawd's usual place, and the one he stands on
    opxy::u32 gone;                // steps the picture has moved on: which nodes show which step
    opxy::i32 from_x, from_y;      // where the hop began, px
    opxy::i32 from_slip;           // how far off its place the picture was then, px
    opxy::i32 at_x, at_y, slip;    // the same now
    opxy::i32 arc;                 // how high this hop goes, px
};
}
