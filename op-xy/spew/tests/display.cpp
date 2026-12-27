// The Clawd page's checks: every frame valid, the redraw small while a beat plays
// through the effect itself, and still once the repeats have gone.
#include "../fx.cpp"
#include "../display.cpp"
#include "fx_check.h"

using namespace fx_check;

static void film_one(const char* name, double chaos, double feedback, u32 rate, u32 beat, bool reduced = false) {
    static spew::DisplayState state;
    static spew::Frame frame;
    Send<spew::State> send(spew::kBufferWords);
    send.parameters[0] = knob(chaos);
    send.parameters[1] = knob(feedback);
    send.parameters[2] = choice(rate, FXC_RATES);
    send.parameters[3] = full;
    std::memset(&state, 0, sizeof state);
    spew::display_reset(state);
    film(name, send, spew::process, [beat](u32 n, u32) { return click(n, beat); }, frame,
         [](const opxy::EffectScreenInput& input, spew::Frame& out) { spew::display(state, input, out); }, reduced);
}

int main() {
    film_one("defaults, held sound", 0.5, 0.55, FXC_RATE_SIXTEENTH, 64);
    film_one("128ths, most chaos", 1, 1, FXC_RATES - 1, 64);
    film_one("all at the most, a beat", 1, 1, FXC_RATES - 1, 11025);
    film_one("torn a little, a beat", 0.85, 0.9, 12, 11025);
    film_one("bars, a beat", 0, 0.5, 0, 22050);
    film_one("reduced motion", 1, 1, FXC_RATES - 1, 64, true);
    check("the page's state is as declared", sizeof(spew::DisplayState) == 1140);
    if (!failures) std::puts("spew: all page checks passed");
    return failures ? 1 : 0;
}
