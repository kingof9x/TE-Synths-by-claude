#pragma once
#include <opxy_generated/blot/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include <opxy/ui/PageHeader.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace blot {
struct DisplayState {
    opxy::draw::PageHeader header;
    opxy::u32 started;
    opxy::i32 since_note;     // Q10 s since the last note start
    opxy::i32 swell;          // the filter envelope as the blot shows it, Q10: 1024 at a note's start
    opxy::u32 flying;         // droplets the last note threw
    opxy::u32 flash;          // the last note was accented
    clawd::Lean lean;
};
}
