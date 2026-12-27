// The engine's checks: the tempo changes the speed and the key the pitch, each on
// its own in stretch mode and together in repitch mode; the output stays within
// the declared peak; a loop goes on and a once-through ends; no sample is silence.
#include "../sample.cpp"
#include <cmath>
#include <cstdio>
#include <vector>

using opxy::i32;
using opxy::u32;

static int failures = 0;
static void check(const char* name, bool ok) {
    if (!ok) {
        std::printf("FAIL %s\n", name);
        ++failures;
    }
}

const i32 full = 0x7fffffff, half = 0x40000000;
const u32 middle_c_step = 25480134;                  // 261.63 Hz at 44.1 kHz, as a synth's phase step
const u32 tone_hz = 441, seconds = 2;

struct Heard { double hz, hz_right, peak, length; bool bounded; };

// Plays a note for `play_seconds` and reports the pitch of the first half second (from
// zero crossings), the peak, and how long until the output stays silent.
static Heard play(const opxy::SampleView& sample, const i32 (&parameters)[8], u32 project_bpm_x10, u32 step, double play_seconds = 6,
                  u32 level = opxy::sample_unity_level, u32 channels = 2) {
    static stretch::Voice voice;
    stretch::initialize(voice, sample);
    stretch::start(voice);
    u32 pitch[opxy::block_frames];
    for (u32& p : pitch) p = step;
    i32 output[2 * opxy::block_frames];
    Heard heard = {0, 0, 0, 0, true};
    const u32 blocks = static_cast<u32>(play_seconds * 44100 / opxy::block_frames);
    u32 crossings[2] = {0, 0}, last_sound = 0;
    i32 before[2] = {0, 0};
    for (u32 n = 0; n < blocks; ++n) {
        const opxy::SampleBlock block{output, parameters, pitch, opxy::Transport{project_bpm_x10, 0, true},
            opxy::SampleRegion{0, sample.frames, level, false, 0, sample.frames, sample.frames}, nullptr, 0, channels, 0, 0, false};
        stretch::render_sample(voice, block);
        for (u32 i = 0; i < opxy::block_frames; ++i) {
            for (u32 c = 0; c < channels; ++c) {
                const i32 value = output[i * channels + c];
                heard.bounded = heard.bounded && value >= -1073741824 && value <= 1073741824;
                const double size = std::fabs(value / 2147483648.0);
                heard.peak = size > heard.peak ? size : heard.peak;
                if (size > 0.0005) last_sound = n;
                if (n * opxy::block_frames + i >= 4410 && n * opxy::block_frames + i < 4410 + 22050 && before[c] < 0 && value >= 0) ++crossings[c];
                before[c] = value;
            }
        }
    }
    heard.hz = crossings[0] * 2.0;
    heard.hz_right = crossings[1] * 2.0;
    heard.length = (last_sound + 1) * opxy::block_frames / 44100.0;
    return heard;
}

int main() {
    // Two seconds of a 441 Hz sine, and a stereo one with 882 Hz on the right.
    std::vector<opxy::i16> mono(44100 * seconds), stereo(2 * 44100 * seconds);
    for (u32 i = 0; i < 44100 * seconds; ++i) {
        mono[i] = static_cast<opxy::i16>(30000 * std::sin(2 * M_PI * tone_hz * i / 44100.0));
        stereo[2 * i] = mono[i];
        stereo[2 * i + 1] = static_cast<opxy::i16>(30000 * std::sin(2 * M_PI * 2 * tone_hz * i / 44100.0));
    }
    const opxy::SampleView one = {mono.data(), 44100 * seconds, 44100, 1}, two = {stereo.data(), 44100 * seconds, 44100, 2};
    const i32 tempo120 = static_cast<i32>(0.4 * 2147483648.0);
    // start, end, pitch, tempo, play, reverse, mode
    const i32 loop_stretch[8] = {0, full, half, tempo120, 0, 0, 0}, once_stretch[8] = {0, full, half, tempo120, full, 0, 0};
    const i32 once_repitch[8] = {0, full, half, tempo120, full, 0, full}, once_reverse[8] = {0, full, half, tempo120, full, full, 0};
    const i32 once_up[8] = {0, full, full, tempo120, full, 0, 0}, half_loop[8] = {half, full, half, tempo120, full, 0, full};

    Heard h = play(one, once_repitch, 1200, middle_c_step);
    std::printf("repitch, same tempo, middle C: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("middle C at the sample's tempo plays it as recorded", std::fabs(h.hz - 441) < 4 && std::fabs(h.length - 2) < 0.05);
    h = play(one, once_repitch, 2400, middle_c_step);
    std::printf("repitch, double tempo: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("repitch: double the tempo is twice as fast and an octave up", std::fabs(h.hz - 882) < 8 && std::fabs(h.length - 1) < 0.05);
    h = play(one, once_stretch, 2400, middle_c_step);
    std::printf("stretch, double tempo: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("stretch: double the tempo is twice as fast at the same pitch", std::fabs(h.hz - 441) < 12 && std::fabs(h.length - 1) < 0.1);
    h = play(one, once_stretch, 600, middle_c_step);
    std::printf("stretch, half tempo: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("stretch: half the tempo is half as fast at the same pitch", std::fabs(h.hz - 441) < 12 && std::fabs(h.length - 4) < 0.1);
    h = play(one, once_stretch, 1200, middle_c_step * 2);
    std::printf("stretch, an octave up the keys: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("stretch: an octave up the keys is an octave up at the same speed", std::fabs(h.hz - 882) < 20 && std::fabs(h.length - 2) < 0.1);
    h = play(one, once_up, 1200, middle_c_step);
    std::printf("stretch, pitch +24: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("the pitch control reaches two octaves up", std::fabs(h.hz - 1764) < 40 && std::fabs(h.length - 2) < 0.1);
    h = play(one, half_loop, 1200, middle_c_step);
    std::printf("the second half only: %.2f s\n", h.length);
    check("start at half plays the second half", std::fabs(h.length - 1) < 0.05);
    h = play(one, once_reverse, 1200, middle_c_step);
    std::printf("reverse: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("reverse plays, and ends", h.peak > 0.2 && std::fabs(h.length - 2) < 0.1);
    h = play(one, loop_stretch, 1200, middle_c_step);
    check("a loop goes on", h.length > 5.9);
    h = play(one, once_stretch, 0, middle_c_step);
    check("with no tempo known it plays at its own speed", std::fabs(h.length - 2) < 0.1);
    h = play(two, once_repitch, 1200, middle_c_step);
    std::printf("stereo: %.0f Hz left, %.0f Hz right\n", h.hz, h.hz_right);
    check("a stereo sample keeps its sides", std::fabs(h.hz - 441) < 4 && std::fabs(h.hz_right - 882) < 8);
    const opxy::SampleView fast = {mono.data(), 44100 * seconds, 22050, 1};
    h = play(fast, once_repitch, 1200, middle_c_step);
    std::printf("a 22.05 kHz file: %.0f Hz, %.2f s\n", h.hz, h.length);
    check("a file at another rate plays at its own speed", std::fabs(h.hz - 220.5) < 3 && std::fabs(h.length - 4) < 0.1);

    bool bounded = true;
    double peak = 0;
    for (unsigned corner = 0; corner < 128; ++corner) {
        i32 parameters[8] = {};
        for (unsigned j = 0; j < 7; ++j) parameters[j] = corner & (1u << j) ? full : 0;
        for (u32 bpm : {0u, 400u, 3000u}) {
            const Heard corner_heard = play(two, parameters, bpm, corner & 1 ? 1u << 28 : middle_c_step / 4, 0.5, 0xffffffffu);
            bounded = bounded && corner_heard.bounded;
            peak = corner_heard.peak > peak ? corner_heard.peak : peak;
        }
    }
    std::printf("every corner at full gain: peak %.3f\n", peak);
    check("the output stays within half scale at every corner", bounded && peak <= 0.5);

    const opxy::SampleView none = {nullptr, 0, 0, 0};
    h = play(none, loop_stretch, 1200, middle_c_step, 0.2);
    check("no sample is silence", h.peak == 0);
    return failures ? 1 : 0;
}
