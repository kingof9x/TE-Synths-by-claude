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
    opxy::u32 serial;              // the player's step count when Clawd last moved
    opxy::i32 since;               // Q10 s since then
    opxy::i32 from_x, from_y;      // where the hop began, px
    opxy::i32 at_x, at_y;          // where Clawd stands, or lands, px
    opxy::i32 arc;                 // how high this hop goes, px
    opxy::u32 line;                // the chosen key and its length when last drawn
    opxy::i32 look;                // Q10 s the page still shows the line's end, after its length changed
};
}
