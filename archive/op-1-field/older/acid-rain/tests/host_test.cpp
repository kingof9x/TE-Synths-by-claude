// Host-side test of acid rain: compiles acid_rain.cpp for a computer (OP1F_HOST, as open-field's
// tools/tests/host do) and renders notes through acid_rain_render exactly as the base would call it:
// 128 frames a block at 88,200 Hz, one voice per call, with OP1F_VOICE_* events.
// It checks: silence before a note begins, sound after it does (not silent), no sample at or near
// full scale (no clipping) at every corner of the eight values and at the lowest and highest
// notes, finite decay to silence, and the page's text for a few values.
// It proves nothing about the OP-1 Field itself: not the CPU cost, not the sound on the unit.
//
//   g++ -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -o host_test tests/host_test.cpp && ./host_test [out.wav]
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

#include "../acid_rain.cpp"

// What the base would offer; the test stands in for it.
extern "C" const Op1fCard op1f_card_acid_rain = {};
static int heard[8];
static std::vector<std::string> painted;
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void op1f_paint_box(void*, int, int, int, int, unsigned) {}
extern "C" int op1f_paint_text(void*, int, int, const char* text, unsigned, int) { painted.push_back(text); return 0; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned index, int* out) { *out = heard[index]; return 0; }

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static const unsigned RATE = 88200;
static unsigned step_of(int midi) {  // the phase step a frame at 88,200 Hz, 2^32 a cycle
    const double hz = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
    return (unsigned)(hz / RATE * 4294967296.0);
}

struct Rig {
    alignas(8) unsigned char memory[6][512];
    int out[128];
    std::vector<float> wav;
    Rig() { std::memset(memory, 0, sizeof memory); }
    // One block of one voice. Answers the block's peak |sample| as a share of full scale.
    double block(unsigned voice, const int* values, int midi, int velocity, unsigned events) {
        Op1fVoiceBlock b;
        std::memset(&b, 0, sizeof b);
        b.bytes = 52; b.slot = 0; b.voice = voice; b.frames = 128; b.rate = RATE;
        b.out = out; b.values = values; b.step = step_of(midi); b.velocity = velocity << 24;
        b.events = events; b.state = memory[voice];
        for (int& x : out) x = 0x5a5a5a5a;  // render must write every frame
        acid_rain_render(&b);
        double peak = 0;
        for (int x : out) { const double v = std::fabs(x / 2147483648.0); if (v > peak) peak = v; wav.push_back((float)(x / 2147483648.0)); }
        return peak;
    }
};

// A note: `held` blocks with the key down, then `tail` more after it is let go.
static double note(Rig& rig, unsigned voice, const int* values, int midi, int velocity, int held, int tail, double* last = 0) {
    double peak = 0, p = 0;
    for (int i = 0; i < held + tail; ++i) {
        unsigned events = (i == 0 ? (unsigned)OP1F_VOICE_BEGINS : 0u) | (i == held ? (unsigned)OP1F_VOICE_ENDS : 0u);
        p = rig.block(voice, values, midi, velocity, events);
        if (p > peak) peak = p;
    }
    if (last) *last = p;
    return peak;
}

static void write_wav(const char* path, const std::vector<float>& s) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    const unsigned n = (unsigned)s.size(), bytes = n * 2;
    auto u32w = [&](unsigned v) { std::fwrite(&v, 4, 1, f); };
    auto u16w = [&](unsigned short v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32w(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32w(16); u16w(1); u16w(1); u32w(RATE); u32w(RATE * 2); u16w(2); u16w(16);
    std::fwrite("data", 1, 4, f); u32w(bytes);
    for (float x : s) { int v = (int)std::lround(x * 32767.0); v = v > 32767 ? 32767 : v < -32768 ? -32768 : v; u16w((unsigned short)(short)v); }
    std::fclose(f);
}

int main(int argc, char** argv) {
    // cutoff, reso, env mod, decay, accent, slide, ph, dew: the recipe's starting values
    const int start[8] = {400, 40, 50, 30, 2, 0, 70, 0};
    Rig rig;

    // 1. Before any note: silence, though FRESH says the voice is ours.
    double p = rig.block(0, start, 48, 100, OP1F_VOICE_FRESH);
    p = std::max(p, rig.block(0, start, 48, 100, 0));
    check(p == 0.0, "silent before OP1F_VOICE_BEGINS");

    // 2. A plain note at the starting values: sound, and not clipped.
    double last = 0;
    p = note(rig, 0, start, 36, 80, 60, 30, &last);
    std::printf("      C2 at the starting values: peak %.3f of full scale\n", p);
    check(p > 0.02, "a note at the starting values is not silent");
    check(p < 0.75, "a note at the starting values does not clip");

    // 3. A short line: notes of different pitch and velocity (accent on auto takes 100 and up).
    const int line[8] = {36, 36, 48, 36, 39, 36, 43, 46};
    double line_peak = 0;
    for (int i = 0; i < 8; ++i) line_peak = std::max(line_peak, note(rig, i % 2, start, line[i], i % 3 == 2 ? 120 : 70, 20, 10));
    check(line_peak > 0.02 && line_peak < 0.75, "a line of eight notes sounds and does not clip");

    // 4. Every corner of the eight values, at the lowest, a low and the highest notes.
    const int lows[8] = {0, 0, 0, 0, 0, 0, 20, 0}, highs[8] = {1000, 100, 100, 100, 2, 2, 70, 100};
    double worst = 0, quietest = 1;
    int nan_or_stuck = 0;
    for (unsigned corner = 0; corner < 256; ++corner) {
        int v[8];
        for (int i = 0; i < 8; ++i) v[i] = (corner >> i & 1) ? highs[i] : lows[i];
        Rig r;
        r.block(0, v, 60, 100, OP1F_VOICE_FRESH);
        double peak = 0;
        const int notes[4] = {0, 24, 36, 127};
        for (int k = 0; k < 4; ++k) {
            // stacked hard notes on two voices: accents build up, slides and legato happen
            peak = std::max(peak, note(r, k & 1, v, notes[k], 127, 12, 0));
            peak = std::max(peak, note(r, (k + 1) & 1, v, notes[k] + 7, 127, 12, 0));
        }
        for (int i = 0; i < 6; ++i) r.block(i, v, 36, 0, OP1F_VOICE_ENDS);
        for (int x : r.out) if (x == 0x5a5a5a5a) ++nan_or_stuck;
        if (peak > worst) worst = peak;
        if (peak < quietest) quietest = peak;
    }
    std::printf("      256 corners x 8 notes: loudest peak %.3f, quietest %.4f of full scale\n", worst, quietest);
    check(worst < 0.75, "no corner clips (every peak under 0.75 of full scale)");
    check(nan_or_stuck == 0, "every frame of every block is written");

    // 5. Slide on: the second note glides (its first block sits between the two pitches) and is not silent.
    {
        // The first note doesn't slide: on, it would glide in from whatever the earlier tests
        // played last (shared state), as high as MIDI 134, and the line would start out of range.
        int v[8] = {400, 40, 50, 30, 0, 1, 70, 0}, plain[8] = {400, 40, 50, 30, 0, 0, 70, 0};
        Rig r;
        r.block(0, plain, 48, 100, OP1F_VOICE_FRESH);
        note(r, 0, plain, 36, 100, 20, 0);
        const double q = note(r, 1, v, 48, 100, 20, 10);
        check(q > 0.02, "a slid note sounds");
    }

    // 6. A note fades to silence on its own (the 303's amp decay) while the unit keeps rendering it.
    {
        Rig r;
        r.block(0, start, 48, 100, OP1F_VOICE_FRESH);
        double tail = 1;
        note(r, 0, start, 36, 100, 4000, 1, &tail);  // about 5.8 s held
        check(tail < 0.001, "a held note decays to silence");
    }

    // 7. The page's text.
    {
        const int shown[8] = {1000, 40, 50, 30, 2, 1, 55, 12};
        std::memcpy(heard, shown, sizeof heard);
        painted.clear();
        static char canvas[4];
        paint(canvas, 0, OP1F_SHOWN_UP);
        std::string all;
        for (auto& s : painted) all += s + "|";
        std::printf("      page: %s\n", all.c_str());
        check(all.find("5.6k|cutoff|") != std::string::npos, "the page shows cutoff 1000 as 5.6k");
        check(all.find("0.40s|decay|") != std::string::npos, "the page shows decay 30 as 0.40s");
        check(all.find("auto|accent|on|slide|5.5|ph|12|dew|") != std::string::npos, "the page shows accent, slide, ph and dew");
        heard[0] = 0; painted.clear(); paint(canvas, 0, OP1F_SHOWN_UP);
        check(painted[0] == "220hz", "the page shows cutoff 0 as 220hz");
    }

    if (argc > 1) { write_wav(argv[1], rig.wav); std::printf("      wrote %s\n", argv[1]); }
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
