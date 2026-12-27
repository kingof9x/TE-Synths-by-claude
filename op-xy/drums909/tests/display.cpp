// The Clawd screen's checks: every frame valid, still at rest, and the redraw
// small while a pattern plays across the whole kit.
#include "../display.cpp"
#include "screen_check.h"

using opxy::i32;

static screen_check::Result run(const char* name, i32 control, bool reduced = false, double rate = 8) {
    static drums909::DisplayState state;
    static drums909::Frame frame;
    static i32 level;
    level = control;
    std::memset(&state, 0, sizeof state);
    drums909::display_reset(state);
    opxy::draw::Input input = {};
    input.reduced_motion = reduced;
    return screen_check::play(name, input, frame,
        [](const opxy::draw::Input& raw, bool started, drums909::Frame& out) {
            drums909::display(state, opxy::KitScreenInput(raw, started, {}, {}, {}), out);
        }, [](opxy::draw::Input& raw, opxy::u32 n) {
            // A pattern across the kit: every key in turn, striding by seven.
            raw.trigger_key = 53 + n * 7 % 24;
            raw.trigger_model = raw.trigger_key - 53;
            raw.selected_key = static_cast<opxy::u8>(n / 16 % 24);
            for (unsigned i = 0; i < 8; ++i) raw.trigger_controls[i] = level;
        }, rate);
}

int main() {
    const i32 full = 0x7fffffff, half = 0x40000000;
    screen_check::judge("centred", run("centred", half));
    screen_check::judge("every control full", run("every control full", full));
    screen_check::judge("every control at 0", run("every control at 0", 0));
    screen_check::judge("fast, full", run("fast, full", full, false, 16));
    screen_check::judge("reduced motion", run("reduced motion", full, true));
    return screen_check::failures ? 1 : 0;
}
