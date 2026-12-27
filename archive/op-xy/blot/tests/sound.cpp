// The engine's checks: it sounds, stays bounded at every corner of the controls,
// the filter opens with cutoff, and the envelope closes it again.
#include "../engine.cpp"
#include <cmath>
#include <cstdio>
#include <initializer_list>

using opxy::i32;
using opxy::u32;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

struct Take { double peak, rms, bright, late_bright; bool bounded; };

// Renders `seconds` of one note at `hertz`. "Bright" is the energy of the sample-to-sample difference: more with an open filter.
static Take render(const i32 (&parameters)[8], double hertz, double seconds, bool restart = false) {
    static blot::Voice voice;
    static blot::Shared shared;
    u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = static_cast<u32>(hertz * 4294967296.0 / 44100.0);
    i32 output[opxy::block_frames];
    blot::initialize(voice, shared, 1);
    blot::start(voice, shared, 1);
    Take take = {0, 0, 0, 0, true};
    const unsigned blocks = static_cast<unsigned>(seconds * 44100 / opxy::block_frames);
    double previous = 0, sum = 0, early = 0, late = 0;
    for (unsigned block = 0; block < blocks; ++block) {
        if (restart && block % 43 == 42) blot::start(voice, shared, 1);   // a note every 62 ms
        blot::render(voice, shared, 1, output, parameters, pitch);
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            take.bounded = take.bounded && output[i] >= -1073741824 && output[i] <= 1073741824;
            const double value = output[i] / 2147483648.0;
            take.peak = std::fabs(value) > take.peak ? std::fabs(value) : take.peak;
            sum += value * value;
            const double step = (value - previous) * (value - previous);
            if (block < blocks / 8) early += step;
            if (block >= blocks * 7 / 8) late += step;
            previous = value;
        }
    }
    take.rms = std::sqrt(sum / (blocks * opxy::block_frames));
    take.bright = early;
    take.late_bright = late;
    return take;
}

int main() {
    const i32 full = 0x7fffffff, half = 0x40000000;
    // Every corner of the seven controls, at a low and a high note, with notes restarting.
    bool bounded = true, sounding = true;
    for (unsigned corner = 0; corner < 128; ++corner) {
        i32 parameters[8] = {};
        for (unsigned j = 0; j < 7; ++j) parameters[j] = corner & (1u << j) ? full : 0;
        for (double hertz : {41.2, 1318.5}) {
            const Take take = render(parameters, hertz, 0.4, true);
            bounded = bounded && take.bounded;
            // A shut filter with no envelope passes almost nothing of a high note: only open corners must sound.
            if (parameters[0] || parameters[2]) sounding = sounding && take.peak > 0.001;
        }
    }
    check("every corner within the declared peak", bounded);
    check("every open corner sounds", sounding);

    // The filter: an open cutoff is brighter than a shut one.
    const i32 shut[8] = {full / 4, half, 0, half, 0, 0, 0, 0};
    const i32 open[8] = {full, half, 0, half, 0, 0, 0, 0};
    const Take dark = render(shut, 110, 0.5), bright = render(open, 110, 0.5);
    std::printf("cutoff low: rms %.4f, brightness %.4f; cutoff high: rms %.4f, brightness %.4f\n", dark.rms, dark.bright, bright.rms, bright.bright);
    check("cutoff opens the filter", bright.bright > dark.bright * 20);

    // The envelope: with env mod, a note starts bright and closes over the decay.
    const i32 swept[8] = {full / 4, half, full, full / 4, 0, 0, 0, 0};
    const Take sweep = render(swept, 110, 1.0);
    std::printf("env mod: brightness %.4f in the first eighth of a second, %.5f in the last\n", sweep.bright, sweep.late_bright);
    check("the envelope closes the filter", sweep.bright > sweep.late_bright * 20);

    // Resonance at full with the filter in the middle rings but does not run away.
    const i32 scream[8] = {half, full, full, full, 0, full, full, 0};
    const Take loud = render(scream, 55, 2.0, true);
    std::printf("full resonance, accent and drive: peak %.3f, rms %.3f\n", loud.peak, loud.rms);
    check("full resonance stays bounded", loud.bounded && loud.peak <= 0.5);
    return failures ? 1 : 0;
}
