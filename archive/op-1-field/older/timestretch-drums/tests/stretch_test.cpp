// SPDX-License-Identifier: MIT
// Computer test of timestretch's sound-making core (../ts_dsp.h). It runs the exact code the pack runs, on made-up
// test signals, and checks: the length at 0.5x and 2x, that pitch holds in timestretch mode (and moves in repitch
// mode), that loops stay on the tempo grid, and that nothing clips. Passing here says the arithmetic is right on a
// computer. It says nothing about an OP-1 Field: see README.md, "What is tested".
//
// Build and run (any C++ compiler):
//   g++ -O2 -std=c++11 -o stretch_test stretch_test.cpp && ./stretch_test
//   cl /O2 /EHsc stretch_test.cpp && stretch_test.exe   (a Visual Studio developer prompt)

#define _USE_MATH_DEFINES                                  // M_PI on every compiler
#include "../ts_dsp.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using ts::u32;

static int failures = 0;
static void check(bool ok, const char* what, double got, double want) {
    std::printf("  [%s] %-58s got %.4f, want %.4f\n", ok ? "pass" : "FAIL", what, got, want);
    if (!ok) ++failures;
}

static const u32 RATE_IN = 44100, RATE_OUT = 88200;
static u32 period_for(double bpm) { return (u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0 + 0.5); }

struct Run { std::vector<int> l, r; u32 sounding_frames; };

// Plays one note until the voice says it is over (or `most` output frames), releasing the key after `hold` frames.
static Run play(const std::vector<short>& sample, u32 stereo, u32 mode, u32 length, u32 play_mode, u32 reverse,
                double bpm, u32 step, u32 most, u32 hold = 0xffffffffu) {
    ts::Voice v = {};
    ts::In in = {};
    in.data = sample.data();
    in.stereo = stereo;
    in.room = (u32)sample.size() >> (stereo ? 1 : 0);
    in.start = 0; in.end = 0x7fffffff;
    in.play = play_mode; in.reverse = reverse;
    in.pan = 0x40000000; in.gain = 0x40000000; in.velocity = 0x7f000000;
    in.step = step; in.period = period_for(bpm); in.mode = mode; in.length = length;
    Run run; run.sounding_frames = 0;
    int out[2 * ts::FRAMES];
    for (u32 at = 0; at < most; at += ts::FRAMES) {
        in.events = at == 0 ? (u32)(ts::FRESH | ts::BEGINS) : 0u;
        if (at < hold && at + ts::FRAMES >= hold) in.events |= ts::ENDS;
        u32 still = ts::render(&v, &in, out);
        for (u32 k = 0; k < ts::FRAMES; ++k) { run.l.push_back(out[2 * k]); run.r.push_back(out[2 * k + 1]); }
        if (!still) break;
        run.sounding_frames = at + ts::FRAMES;
    }
    return run;
}

// The strongest repeat (autocorrelation peak) between lo and hi output frames in [from, to): the period in frames.
static double period_of(const std::vector<int>& x, u32 from, u32 to, u32 lo, u32 hi) {
    double best = -1e300; u32 at = lo;
    for (u32 lag = lo; lag <= hi; ++lag) {
        double s = 0;
        for (u32 i = from; i + lag < to; ++i) s += (double)x[i] * (double)x[i + lag];
        if (s > best) { best = s; at = lag; }
    }
    // parabolic refinement around the peak
    auto ac = [&](u32 lag) { double s = 0; for (u32 i = from; i + lag < to; ++i) s += (double)x[i] * (double)x[i + lag]; return s; };
    double a = ac(at - 1), b = ac(at), c = ac(at + 1), d = a - 2 * b + c;
    return d != 0 ? at + 0.5 * (a - c) / d : (double)at;
}

static int peak_abs(const std::vector<int>& x) {
    long long m = 0;
    for (int s : x) { long long a = s < 0 ? -(long long)s : s; if (a > m) m = a; }
    return (int)(m > 0x7fffffff ? 0x7fffffff : m);
}

int main() {
    const u32 N = 88200;                                   // 2 s at 44.1 kHz: one bar of 4/4 at 120 BPM
    const double HZ = 441.0, AMP = 0.9 * 32767.0;
    std::vector<short> sine(N), sine_st(2 * N), clicks(N, 0), sweep(N);
    for (u32 i = 0; i < N; ++i) {
        sine[i] = (short)std::lround(AMP * std::sin(2 * M_PI * HZ * i / RATE_IN));
        sine_st[2 * i] = sine[i]; sine_st[2 * i + 1] = (short)(-sine[i]);
        double t = (double)i / RATE_IN, f0 = 100, f1 = 4000, T = (double)N / RATE_IN;   // a sine sweep 100 Hz to 4 kHz
        sweep[i] = (short)std::lround(32767.0 * std::sin(2 * M_PI * f0 * T / std::log(f1 / f0) * (std::exp(t / T * std::log(f1 / f0)) - 1)));
    }
    for (u32 i = 0; i < N; i += 2205) clicks[i] = 32767;  // a click train: full scale every 50 ms
    const u32 OWN = ts::OWN_SPEED;
    const u32 len = ts::fraction_of(0x7fffffff, N);       // the region the key's full start-to-end gives
    const double natural = 2.0 * len;                     // output frames the region lasts at its own speed

    std::printf("timestretch core test: region %u frames (%.3f s at 44.1 kHz), output at 88.2 kHz\n", len, len / 44100.0);

    struct Case { const char* name; u32 mode; u32 length; double factor; };
    // At 120 BPM the 2 s sample is one bar: 1/2 bar plays it in half the time, 2 bars in twice the time.
    const Case cases[] = {{"timestretch 0.5x (1/2 bar)", ts::MODE_STRETCH, 2, 0.5}, {"timestretch 2x (2 bars)", ts::MODE_STRETCH, 4, 2.0},
                          {"repitch 0.5x (1/2 bar)", ts::MODE_REPITCH, 2, 0.5}, {"repitch 2x (2 bars)", ts::MODE_REPITCH, 4, 2.0}};
    for (const Case& c : cases) {
        std::printf("\n%s, sine 441 Hz, play once\n", c.name);
        Run run = play(sine, 0, c.mode, c.length, ts::PLAY_ONCE, 0, 120.0, OWN, 2000000);
        double want = natural * c.factor;
        check(std::fabs(run.sounding_frames - want) <= want * 0.01 + 2 * ts::FRAMES, "length in output frames (within 1%)", run.sounding_frames, want);
        u32 mid = (u32)(want * 0.5), span = 16384;
        double per = period_of(run.l, mid - span / 2, mid + span / 2, 40, 900);
        double hz = RATE_OUT / per;
        double want_hz = c.mode == ts::MODE_STRETCH ? HZ : HZ / c.factor;
        check(std::fabs(hz - want_hz) <= want_hz * 0.01, c.mode == ts::MODE_STRETCH ? "pitch held (Hz, within 1%)" : "pitch moves with speed (Hz, within 1%)", hz, want_hz);
        int pk = peak_abs(run.l);
        check(pk <= (int)(AMP * 65536.0) + 65536 && pk < 0x7fffffff, "no clipping: peak never above the source's", pk / 2147483648.0, AMP / 32768.0);
    }

    std::printf("\nan odd tempo, 97 BPM, 1 bar, timestretch: length follows the tempo, pitch holds\n");
    {
        double want = 2.0 * 4 * 96 * (44100.0 * 60.0 / 97.0 / 96.0);   // one bar of 4/4 at 97 BPM, in output frames
        Run run = play(sine, 0, ts::MODE_STRETCH, 3, ts::PLAY_ONCE, 0, 97.0, OWN, 2000000);
        check(std::fabs(run.sounding_frames - want) <= want * 0.01 + 2 * ts::FRAMES, "length in output frames (within 1%)", run.sounding_frames, want);
        u32 mid = (u32)(want * 0.5);
        double hz = RATE_OUT / period_of(run.l, mid - 8192, mid + 8192, 40, 900);
        check(std::fabs(hz - HZ) <= HZ * 0.01, "pitch held (Hz, within 1%)", hz, HZ);
    }

    std::printf("\nkey pitch +12 in timestretch at 1 bar: length stays, pitch doubles\n");
    {
        Run run = play(sine, 0, ts::MODE_STRETCH, 3, ts::PLAY_ONCE, 0, 120.0, OWN * 2, 2000000);
        check(std::fabs(run.sounding_frames - natural) <= natural * 0.01 + 2 * ts::FRAMES, "length in output frames (within 1%)", run.sounding_frames, natural);
        u32 mid = (u32)(natural * 0.5);
        double hz = RATE_OUT / period_of(run.l, mid - 8192, mid + 8192, 40, 900);
        check(std::fabs(hz - 2 * HZ) <= 2 * HZ * 0.01, "pitch an octave up (Hz, within 1%)", hz, 2 * HZ);
    }

    std::printf("\nstereo, reversed, timestretch 2x: length, and left/right kept apart\n");
    {
        Run run = play(sine_st, 1, ts::MODE_STRETCH, 4, ts::PLAY_ONCE, 1, 120.0, OWN, 2000000);
        double want = natural * 2;
        check(std::fabs(run.sounding_frames - want) <= want * 0.01 + 2 * ts::FRAMES, "length in output frames (within 1%)", run.sounding_frames, want);
        double corr = 0, el = 0;
        for (u32 i = 100000; i < 200000; ++i) { corr += (double)run.l[i] * run.r[i]; el += (double)run.l[i] * run.l[i]; }
        check(corr / el < -0.95, "right is the left inverted, as the source (correlation)", corr / el, -1.0);
    }

    std::printf("\nclick train and sine sweep at full scale, both modes, 0.5x and 2x: no clipping\n");
    for (u32 mode = 0; mode < 2; ++mode)
        for (u32 length = 2; length <= 4; length += 2)
            for (int which = 0; which < 2; ++which) {
                Run run = play(which ? sweep : clicks, 0, mode, length, ts::PLAY_ONCE, 0, 120.0, OWN, 2000000);
                int pk = peak_abs(run.l);
                char what[96];
                std::snprintf(what, sizeof what, "%s %s %s peak below full scale", which ? "sweep" : "clicks", mode ? "stretch" : "repitch", length == 2 ? "0.5x" : "2x");
                check(pk <= 32767 * 65536 && pk < 0x7fffffff, what, pk / 2147483648.0, 32767.0 / 32768.0);
            }

    std::printf("\nloop play on the tempo grid: one click at the region's start, 1/2 bar at 120 BPM, 8 loops\n");
    {
        std::vector<short> one(N, 0);
        for (u32 i = 0; i < 64; ++i) one[i] = (short)(32000 - i * 500);   // a short decaying click at the very start
        const double grid = 2.0 * ts::bars_frames(period_for(120.0), 2);  // output frames a loop should last
        for (u32 mode = 0; mode < 2; ++mode) {
            Run run = play(one, 0, mode, 2, ts::PLAY_LOOP, 0, 120.0, OWN, (u32)(grid * 8.5));
            double worst = 0;
            for (u32 k = 1; k < 8; ++k) {                  // the loudest frame within half a loop of each grid line
                u32 centre = (u32)(grid * k), from = centre - (u32)(grid / 2), at = from; long long best = -1;
                for (u32 i = from; i < centre + (u32)(grid / 2) && i < run.l.size(); ++i) { long long a = std::llabs((long long)run.l[i]); if (a > best) { best = a; at = i; } }
                double off = std::fabs((double)at - centre);
                if (off > worst) worst = off;
            }
            double allowed = mode ? ts::GRAIN : 2.0;      // repitch: to the frame; timestretch: within one grain (46 ms)
            char what[96];
            std::snprintf(what, sizeof what, "%s: loop start's worst distance from the grid (frames)", mode ? "timestretch" : "repitch");
            check(worst <= allowed, what, worst, allowed);
        }
    }

    std::printf("\ngate play: the voice ends shortly after the key is let go\n");
    {
        Run run = play(sine, 0, ts::MODE_STRETCH, 4, ts::PLAY_GATE, 0, 120.0, OWN, 2000000, 20000);
        check(run.sounding_frames <= 20000 + 512, "frames sounding after a 20,000-frame hold", run.sounding_frames, 20000 + 256);
    }

    std::printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
