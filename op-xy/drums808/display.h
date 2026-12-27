#pragma once
#include <opxy_generated/drums808/parameters.hpp>
#include <opxy/ui/MachineScreen.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace drums808 {
struct DisplayState {
    opxy::u32 started;
    opxy::i32 since_note;                       // Q10 s since the last hit
    opxy::i32 ringing[screen::piece_count];     // Q10 s each piece still rings for
    opxy::i32 struck[screen::piece_count];      // Q10 s since each piece was struck
    opxy::u32 piece, key, model;                // the last hit: its piece, key (0..23) and sound
    opxy::u32 open;                             // the hat's last hit was an open one
    opxy::u32 sparks;                           // how many fly off the last hit
    opxy::i32 spread;                           // and how far, px
    opxy::i32 go;                               // Q10 px Clawd stands from the middle of the kit
    clawd::Lean lean;
};
}
