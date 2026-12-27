// The Clawd page's checks: every frame valid, the redraw small while a beat plays
// through the effect itself, and still once the repeats have gone.
#include "../fx.cpp"
#include "../display.cpp"
#include "fx_check.h"

using namespace fx_check;

static void film_one(const char* name, u32 time, double feedback, double tone, u32 beat, bool reduced = false) {
    static tapeecho::DisplayState state;
    static tapeecho::Frame frame;
    Send<tapeecho::State> send(tapeecho::kBufferWords);
    send.parameters[0] = length(time);
    send.parameters[1] = knob(feedback);
    send.parameters[2] = knob(tone);
    send.parameters[3] = full;
    std::memset(&state, 0, sizeof state);
    tapeecho::display_reset(state);
    film(name, send, tapeecho::process, [beat](u32 n, u32) { return click(n, beat); }, frame,
         [](const opxy::EffectScreenInput& input, tapeecho::Frame& out) { tapeecho::display(state, input, out); }, reduced);
}

int main() {
    film_one("defaults, a beat", 5, 0.45, 1, 22050);
    film_one("longest, most feedback", 7, 1, 1, 22050);
    film_one("shortest, sixteenths", 0, 1, 0.5, 5512);
    film_one("reduced motion", 5, 1, 1, 22050, true);
    check("the page's state is as declared", sizeof(tapeecho::DisplayState) == 64);
    if (!failures) std::puts("tape echo: all page checks passed");
    return failures ? 1 : 0;
}
