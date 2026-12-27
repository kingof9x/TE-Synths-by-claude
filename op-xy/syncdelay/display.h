#pragma once
#include <opxy_generated/syncdelay/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include "display_tables.h"
#include "clawd_motion.h"
#include "fx_page.h"

namespace syncdelay {
struct DisplayState {
    opxy::u32 started;
    fxpage::Heard heard;
    fxpage::Hits hits;
    clawd::Lean lean;
};
}
