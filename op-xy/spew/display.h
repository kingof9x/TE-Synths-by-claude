#pragma once
#include <opxy_generated/spew/parameters.hpp>
#include <opxy/ui/ParameterHeader.hpp>
#include "display_tables.h"
#include "fx_page.h"
#include "fxcore.h"
#include "spewscene.h"

namespace spew {
struct DisplayState {
    opxy::u32 started;
    fxpage::Heard heard;
    opxy::u32 turn;         // which part of the picture this frame moves, 0 .. 3
    opxy::u32 waited;       // Q10 seconds the scene has yet to live through
    opxy::u32 open;         // sound comes in
    opxy::u32 closed_at;    // when it stopped, on the scene's clock
    ss_scene scene;
    ss_part parts[screen::place_count];
};
}
