// The kit's checks: every sound plays, stays within the declared peak at every
// corner of its controls, and rings out to silence; a closed hat cuts an open one.
#include "../engine.cpp"
#include <cmath>
#include <cstdio>

using opxy::i32;
using opxy::u32;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

static drums808::Voice voices[2];
static drums808::Shared shared;

// One block of voice `v` playing `model`; returns its peak.
static double block(unsigned v, u32 model, const i32 (&parameters)[8], bool& bounded) {
    u32 pitch[opxy::block_frames] = {};
    i32 output[opxy::block_frames];
    drums808::drum_select(voices[v], shared, v + 1, model);
    drums808::render(voices[v], shared, v + 1, output, parameters, pitch);
    double peak = 0;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        bounded = bounded && output[i] >= -1073741824 && output[i] <= 1073741824;
        const double value = std::fabs(output[i] / 2147483648.0);
        peak = value > peak ? value : peak;
    }
    return peak;
}

int main() {
    const i32 full = 0x7fffffff, half = 0x40000000;
    drums808::initialize(voices[0], shared, 1);
    drums808::initialize(voices[1], shared, 2);
    bool bounded = true, sounding = true, ends = true;
    for (u32 model = 0; model < drums808::sound_count; ++model) {
        for (unsigned corner = 0; corner < 16; ++corner) {
            i32 parameters[8] = {};
            for (unsigned j = 0; j < 4; ++j) parameters[j] = corner & (1u << j) ? full : 0;
            drums808::start(voices[0], shared, 1);
            double peak = 0;
            unsigned blocks = 0;
            // The longest sound at the longest decay rings about 20 s.
            for (; blocks < 30 * 690 && !drums808::finished(voices[0], shared); ++blocks) {
                const double value = block(0, model, parameters, bounded);
                peak = value > peak ? value : peak;
            }
            sounding = sounding && peak > 0.005;
            ends = ends && drums808::finished(voices[0], shared);
            if (peak <= 0.005) std::printf("  %s at corner %u peaks at %.4f\n", drums808::model_name(model), corner, peak);
        }
        const i32 centre[8] = {half, half, half, half};
        drums808::start(voices[0], shared, 1);
        double peak = 0;
        unsigned blocks = 0;
        for (; blocks < 30 * 690 && !drums808::finished(voices[0], shared); ++blocks) {
            const double value = block(0, model, centre, bounded);
            peak = value > peak ? value : peak;
        }
        std::printf("%-9s peak %.3f, %4.0f ms\n", drums808::model_name(model), peak, blocks * 64 / 44.1);
    }
    check("every sound within the declared peak", bounded);
    check("every sound plays at every corner", sounding);
    check("every sound rings out", ends);

    // An open hat (key 9) rings for a while; a closed hat (key 7) on another voice cuts it short.
    const i32 centre[8] = {half, half, half, half};
    unsigned alone = 0, cut = 0;
    drums808::start(voices[0], shared, 1);
    for (; alone < 3000 && !drums808::finished(voices[0], shared); ++alone) block(0, 9, centre, bounded);
    drums808::start(voices[0], shared, 1);
    for (unsigned n = 0; n < 20; ++n) block(0, 9, centre, bounded);
    drums808::start(voices[1], shared, 2);
    for (; cut < 3000 && !drums808::finished(voices[0], shared); ++cut) { block(0, 9, centre, bounded); block(1, 7, centre, bounded); }
    std::printf("open hat: %u blocks alone, %u after a closed hat\n", alone, cut + 20);
    check("a closed hat cuts an open one", cut + 20 < alone / 2);
    return failures ? 1 : 0;
}
