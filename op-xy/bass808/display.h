#pragma once
#include <opxy_generated/bass808/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include <opxy/ui/PageHeader.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace bass808 {
// A wave on the floor: how far it has travelled (Q10 px; negative when none) and how far it will.
struct Wave { opxy::i32 radius, reach; };

struct DisplayState {
    opxy::draw::PageHeader header;
    opxy::u32 started;
    opxy::i32 since_note;        // Q10 s since the last note start
    opxy::i32 since_wave;        // Q10 s since a wave last left the speaker
    opxy::i32 jump_height, jump_time;   // the jump under way, as its note found the controls: Q10 px, Q10 s
    opxy::u32 waves_due;         // waves the last note still has to send
    opxy::u32 next_wave, side;
    clawd::Lean lean;
    Wave waves[screen::wave_count];
};
}
