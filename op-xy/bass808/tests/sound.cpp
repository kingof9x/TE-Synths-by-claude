// The engine's checks: it sounds, stays within the declared peak at every corner
// of the controls, plays the note it is given once the punch is over, and decays.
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

struct Take { double peak, early, late; int crossings; };

// Renders `seconds` of the note that sounds at `hertz` and measures it.
static Take render(const i32 (&parameters)[8], double hertz, double seconds) {
    static bass808::Voice voice;
    static bass808::Shared shared;
    u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = static_cast<u32>(4 * hertz * 4294967296.0 / 44100.0)   /* the key is two octaves above the note */;
    i32 output[opxy::block_frames];
    bass808::initialize(voice, shared, 1);
    bass808::start(voice, shared, 1);
    Take take = {0, 0, 0, 0};
    const unsigned blocks = static_cast<unsigned>(seconds * 44100 / opxy::block_frames);
    i32 previous = 0;
    for (unsigned block = 0; block < blocks; ++block) {
        bass808::render(voice, shared, 1, output, parameters, pitch);
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            const double value = std::fabs(output[i] / 2147483648.0);
            take.peak = value > take.peak ? value : take.peak;
            if (block < blocks / 8) take.early = value > take.early ? value : take.early;
            if (block >= blocks * 7 / 8) {
                take.late = value > take.late ? value : take.late;
                take.crossings += previous < 0 && output[i] >= 0;
            }
            previous = output[i];
        }
    }
    return take;
}

int main() {
    const i32 full = 0x7fffffff, half = 0x40000000;
    // Every corner of the eight controls stays within half scale (outputPeakQ31).
    bool bounded = true, sounding = true;
    for (unsigned corner = 0; corner < 256; ++corner) {
        i32 parameters[8];
        for (unsigned j = 0; j < 8; ++j) parameters[j] = corner & (1u << j) ? full : 0;
        const Take take = render(parameters, 55, 0.2);
        bounded = bounded && take.peak <= 0.5;
        sounding = sounding && take.peak > 0.01;
    }
    check("every corner within the declared peak", bounded);
    check("every corner sounds", sounding);

    // No punch, long decay, clean: one second of A1 holds 55 Hz in its last eighth.
    const i32 plain[8] = {0, half, full, 0, full, 0, 0, 0};
    const Take a1 = render(plain, 55, 1.0);
    std::printf("A1: %d cycles in the last eighth of a second (55 Hz is 6 or 7)\n", a1.crossings);
    check("plays the note it is given", a1.crossings >= 6 && a1.crossings <= 7);

    // The shortest decay is gone within a quarter of a second; hold keeps it.
    const i32 brief[8] = {half, half, 0, 0, full, 0, 0, 0};
    const Take cut = render(brief, 55, 0.25);
    std::printf("shortest decay: peak %.3f, %.5f at the end\n", cut.early, cut.late);
    check("the shortest decay dies away", cut.late < cut.early / 100);
    const i32 held[8] = {half, half, 0, 0, full, 0, 0, full};
    const Take kept = render(held, 55, 0.25);
    check("hold keeps the note", kept.late > kept.early / 2);
    return failures ? 1 : 0;
}
