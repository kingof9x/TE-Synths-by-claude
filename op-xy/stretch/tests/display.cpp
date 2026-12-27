// The Clawd screen's checks: the waveform is the sample's (every step from its
// lowest to its highest value), the markers follow the controls, every frame is
// valid, the redraw is small while notes play and nothing moves at rest.
#include "../display.cpp"
#include "screen_check.h"
#include <cmath>

using opxy::i32;
using opxy::u32;

static opxy::draw::SampleOverview overview;
extern "C" const opxy::draw::SampleOverview* opxy_sample_overview() { return &overview; }

static stretch::DisplayState state;
static stretch::Frame frame;

static screen_check::Result run(const char* name, const i32 (&slots)[8], bool reduced = false, double rate = 8) {
    std::memset(&state, 0, sizeof state);
    stretch::display_reset(state);
    return screen_check::play(name, screen_check::synth_input(slots, reduced), frame,
        [](const opxy::draw::Input& raw, bool started, stretch::Frame& out) {
            stretch::display(state, opxy::SampleScreenInput(raw, started, {}, {}, {}), out);
        }, [](opxy::draw::Input&, u32) {}, rate);
}

int main() {
    const i32 full = 0x7fffffff, half = 0x40000000;
    const i32 whole[8] = {0, full, half, half, 0, 0, 0}, part[8] = {half / 2, half, half, half, 0, full, 0};

    // No sample: a flat line, no markers, a message.
    screen_check::judge("no sample", run("no sample", whole));
    screen_check::check("no sample: the markers are hidden", frame.nodes[stretch::screen::mark].x >= 480 * 1024);

    // A sample: a burst that swells and fades, with its lows and highs unlike each other.
    overview = {};
    overview.generation = 7;
    overview.assigned = overview.loaded = 1;
    overview.frames = 441000;
    overview.rate = 44100;
    overview.channels = 2;
    overview.end = overview.frames;
    for (u32 i = 0; i < opxy::draw::overview_bins; ++i) {
        const double swell = std::sin(M_PI * i / 95.0);
        overview.high[i] = static_cast<opxy::i16>(32767 * swell * (0.5 + 0.5 * std::sin(i * 0.7)));
        overview.low[i] = static_cast<opxy::i16>(-32768 * swell * (0.5 + 0.5 * std::cos(i * 0.4)));
        if (overview.high[i] < 0) overview.high[i] = 0;
    }
    screen_check::judge("the whole sample", run("the whole sample", whole));
    bool true_to_sample = true, in_place = true;
    namespace s = stretch::screen;
    for (u32 bin = 0; bin < opxy::draw::overview_bins; ++bin) {
        const u32 k = bin / (s::edge - 1), j = bin % (s::edge - 1);
        const auto& path = frame.paths[k];
        i32 top = -(overview.high[bin] * s::wave_half >> 5), bottom = -(overview.low[bin] * s::wave_half >> 5);
        if (bottom - top < 1024) { const i32 middle = (top + bottom) / 2; top = middle - 512; bottom = middle + 512; }
        true_to_sample = true_to_sample && path.points[j].y == top && path.points[2 * s::edge - 1 - j].y == bottom;
        // Where the step is on the screen, px: the middle of its 4.5 px.
        const double x = (frame.nodes[k].x + path.points[j].x) / 1024.0, wanted = s::wave_x + (bin + 0.5) * s::wave_width / 96.0;
        in_place = in_place && std::fabs(x - wanted) < 0.01 && path.points[2 * s::edge - 1 - j].x == path.points[j].x;
    }
    screen_check::check("every step of the waveform runs from the sample's lowest to its highest value", true_to_sample);
    screen_check::check("every step of the waveform is in its place across the screen", in_place);
    screen_check::check("the whole sample: the markers stand at its ends",
                        frame.nodes[s::mark].x == s::wave_x * 1024 && frame.nodes[s::mark + 1].x >= (s::wave_x + s::wave_width - 1) * 1024);

    screen_check::judge("part of it, backwards", run("part of it, backwards", part));
    std::printf("markers at %d and %d px\n", frame.nodes[s::mark].x >> 10, frame.nodes[s::mark + 1].x >> 10);
    screen_check::check("a quarter to a half: the markers stand there",
                        std::abs((frame.nodes[s::mark].x >> 10) - (s::wave_x + s::wave_width / 4)) <= 1 &&
                        std::abs((frame.nodes[s::mark + 1].x >> 10) - (s::wave_x + s::wave_width / 2)) <= 1);
    screen_check::judge("fast notes", run("fast notes", whole, false, 16));
    screen_check::judge("reduced motion", run("reduced motion", whole, true));

    // A new sample redraws the waveform once.
    const u32 key = frame.paths[0].key;
    overview.generation = 8;
    overview.high[10] = 1000;
    opxy::draw::Input raw = screen_check::synth_input(whole);
    raw.track = 1;
    raw.elapsed = 34;
    stretch::display(state, opxy::SampleScreenInput(raw, false, {}, {}, {}), frame);
    const u32 changed = frame.paths[0].key;
    stretch::display(state, opxy::SampleScreenInput(raw, false, {}, {}, {}), frame);
    screen_check::check("a new sample redraws the waveform, once", changed != key && frame.paths[0].key == changed);
    return screen_check::failures ? 1 : 0;
}
