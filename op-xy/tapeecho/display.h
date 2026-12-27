#pragma once
#include <opxy_generated/tapeecho/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include "display_tables.h"
#include "clawd_motion.h"
#include "fx_page.h"

namespace tapeecho {
struct DisplayState {
    opxy::u32 started;
    fxpage::Heard heard;
    fxpage::Hits hits;
    clawd::Lean lean;
    opxy::i32 angle;        // the clock everything sways by: 1024 a second while the tape sounds
    opxy::u32 loops;        // the loops drawn last
    opxy::u32 key;          // the last path key given out
};
}
