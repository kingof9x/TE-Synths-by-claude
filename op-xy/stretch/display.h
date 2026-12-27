#pragma once
#include <opxy_generated/stretch/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include <opxy/ui/PageHeader.hpp>
#include <opxy/sample_overview.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace stretch {
struct DisplayState {
    opxy::draw::PageHeader header;
    opxy::u32 started;
    opxy::u32 drawn;             // the generation of the sample the waveform shows; 0: the flat line
    opxy::u32 key;               // the last key given to an outline
    opxy::i32 since_note;        // Q10 s since the last note start
    clawd::Lean lean;
};
}
