// The Clawd screen's checks: every frame valid, still at rest, and the redraw
// small while a pattern plays, at the default and the heaviest settings.
#include "../display.cpp"
#include "screen_check.h"

using opxy::i32;

static screen_check::Result run(const char* name, const i32 (&slots)[8], bool reduced = false, double rate = 8) {
    static bass808::DisplayState state;
    static bass808::Frame frame;
    std::memset(&state, 0, sizeof state);
    bass808::display_reset(state);
    return screen_check::play(name, screen_check::synth_input(slots, reduced), frame,
        [](const opxy::draw::Input& raw, bool started, bass808::Frame& out) {
            bass808::display(state, opxy::SynthScreenInput(raw, started, {}, {}, {}), out);
        }, [](opxy::draw::Input&, opxy::u32) {}, rate);
}

int main() {
    const i32 full = 0x7fffffff;
    const i32 defaults[8] = {1288490188, 721554505, 1073741824, 644245094, 1288490188, 429496729, 0, 0};
    const i32 heaviest[8] = {full, full, full, full, full, full, full, full};
    screen_check::judge("defaults", run("defaults", defaults));
    screen_check::judge("heaviest", run("heaviest", heaviest));
    screen_check::judge("slow notes, heaviest", run("slow notes, heaviest", heaviest, false, 2));
    screen_check::judge("reduced motion", run("reduced motion", heaviest, true));
    return screen_check::failures ? 1 : 0;
}
