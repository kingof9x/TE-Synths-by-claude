// The Clawd page's checks: every frame valid, the redraw small while a beat plays
// through the effect itself, and still once the repeats have gone.
#include "../fx.cpp"
#include "../display.cpp"
#include "fx_check.h"

using namespace fx_check;

static void film_one(const char* name, u32 time, double feedback, double spread, u32 beat, bool reduced = false) {
    static syncdelay::DisplayState state;
    static syncdelay::Frame frame;
    Send<syncdelay::State> send(syncdelay::kBufferWords);
    send.parameters[0] = length(time);
    send.parameters[1] = knob(feedback);
    send.parameters[2] = knob(spread);
    send.parameters[3] = full;
    std::memset(&state, 0, sizeof state);
    syncdelay::display_reset(state);
    film(name, send, syncdelay::process, [beat](u32 n, u32) { return click(n, beat); }, frame,
         [](const opxy::EffectScreenInput& input, syncdelay::Frame& out) { syncdelay::display(state, input, out); }, reduced);
}

int main() {
    film_one("defaults, a beat", 5, 0.45, 1, 22050);
    film_one("longest, most feedback", 7, 1, 1, 22050);
    film_one("shortest, sixteenths", 0, 1, 0.5, 5512);
    film_one("reduced motion", 5, 1, 1, 22050, true);
    check("the page's state is as declared", sizeof(syncdelay::DisplayState) == 56);
    if (!failures) std::puts("sync delay: all page checks passed");
    return failures ? 1 : 0;
}
