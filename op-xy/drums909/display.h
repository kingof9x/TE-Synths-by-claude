#pragma once
#include <opxy_generated/drums909/parameters.hpp>
#include <opxy/ui/MachineScreen.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace drums909 {
struct DisplayState {
    opxy::u32 started;
    opxy::i32 since_note;                       // Q10 s since the last hit
    opxy::i32 ringing[screen::piece_count];     // Q10 s each piece still rings for
    opxy::i32 struck[screen::piece_count];      // Q10 s since each piece was struck
    opxy::u32 piece, key, model;                // the last hit: its piece, key (0..23) and sound
    opxy::u32 open;                             // the hat's last hit was an open one
    opxy::u32 beam;                             // which way the beams point, changed by every hat
    opxy::u32 sparks;                           // how many fly off the last hit
    opxy::i32 spread;                           // and how far, px
    clawd::Lean lean;
};
}
