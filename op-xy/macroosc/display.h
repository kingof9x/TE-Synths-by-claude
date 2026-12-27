#pragma once
#include <opxy_generated/macroosc/parameters.hpp>
#include <opxy/ui/Drawing.hpp>
#include "display_tables.h"
#include "clawd_motion.h"

namespace macroosc {
// Four waves (the frame's paths), the eight steps of the header bar, Clawd and its
// eyes, the eyes round the ornaments' hearts, the lights on the lace and the ring of
// dashes: tools/make_panel.py numbers them in display_tables.h. Sixteen
// text slots draw both pages over the stock header: four titles and four values
// in the bar's colours for the page being edited, then four of each in grey for
// the other. A seventeenth writes the model's code over Clawd.
const unsigned kBarSteps = 8;
const unsigned kTitleText = 0, kValueText = 4, kGreyTitleText = 8, kGreyValueText = 12;
struct DisplayState {
  opxy::u32 model;  // The model shown, plus one; 0 before the first frame.
  opxy::u32 page;   // The page being edited, plus one; 0 before the first frame.
  opxy::u32 track;
  opxy::i32 since;  // Q10 seconds since the page last switched.
  opxy::u32 drawn;      // 0 before the first frame.
  opxy::i32 energy;     // How hard the last note still swells the waves, Q10.
  opxy::i32 since_note; // Q10 seconds since the last note start.
  opxy::i32 scroll, shake, sway;  // The waves' phases, turns Q16.
  opxy::u32 clock;      // Q10 seconds of playing: the blink's clock.
  opxy::u32 controls;   // The waves' controls last frame, hashed.
  opxy::u32 stale;      // Ornaments still to reshape: 3 both, 1 the left, 2 the right.
  opxy::u32 turn;       // Which ornament goes first next time.
  opxy::u32 key;        // The last path key given out.
  clawd::Lean lean;     // Clawd's lean on the last note.
  opxy::u32 side;       // Which way the next lean goes.
};
}  // namespace macroosc
