// Computer-side test of the 808 bass engine. MIT License, see NOTICE.
//
// Builds bass808.cpp for a 32-bit computer (OP1F_HOST), plays notes through bass808_render exactly the way the
// base calls it (one voice, 128-frame blocks, the events bitmask) and measures the sound:
//   - silent before a note starts, sounding after
//   - pitch follows the note (fundamental measured from the spectrum)
//   - the punch really starts the pitch higher and lets it fall to the note
//   - nothing reaches full scale (no hard clipping), no DC offset
//   - the engine's own decay reaches near silence
//   - driven low notes do not alias (energy between the harmonics stays tiny)
//   - a pitch change without a new note (what glide/legato hands the engine) is followed smoothly
// It also writes a demo WAV of a short bass line (argument 1, optional).
//
// This proves the DSP on a computer only. It says nothing about the OP-1 Field itself.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "../bass808.cpp"
#include "host/page.h"

// Stand-ins for the base's helpers that the frame function names (never called by these tests).
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
static int page_values[VALUES] = {60, 35, 55, 40, 50, 30, 50, 80};
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = page_values[i & 7u]; return 0; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_extra_engine_twice(const Op1fCard*, const char*) { return 1; }
extern "C" const Op1fCard op1f_card_clawd_808_bass = {};

static const double RATE = 88200.0;
static const double PI = 3.14159265358979323846;
static int failures = 0, checks = 0;

static void check(bool ok, const char* what, const char* where, double got) {
    ++checks;
    if (!ok) {
        ++failures;
        printf("  FAIL %-28s %-40s (%g)\n", what, where, got);
    }
}

static double note_hz(int midi) { return 440.0 * pow(2.0, (midi - 69) / 12.0); }
static unsigned step_of(double hz) { return (unsigned)(hz / RATE * 4294967296.0 + 0.5); }

struct Engine {
    alignas(16) unsigned char memory[VOICE_BYTES];
    int values[VALUES];
    Engine() { memset(memory, 0, sizeof memory); }
    // One block of the note `step` (the unit's key is two octaves above it); samples appended to `to` as -1..1. Returns the block's largest |sample| as an integer.
    long long block(unsigned step, int velocity, unsigned events, std::vector<double>& to) {
        int out[FRAMES];
        for (int k = 0; k < FRAMES; ++k) out[k] = 0x5a5a5a5a;   // must all be written
        Op1fVoiceBlock b = {52u, 0u, 0u, (unsigned)FRAMES, 88200u, out, values, step << 2, velocity, events, 0u, 0u, memory};
        bass808_render(&b);
        long long most = 0;
        for (int k = 0; k < FRAMES; ++k) {
            long long m = out[k] < 0 ? -(long long)out[k] : out[k];
            if (m > most) most = m;
            to.push_back(out[k] / 2147483648.0);
        }
        return most;
    }
};

struct Setting { const char* name; int v[8]; };   // punch, punch time, decay, drive, tone, click, sub, level
static const Setting SETTINGS[] = {
    {"defaults",          {55, 30, 60, 45, 70, 35, 0, 100}},
    {"long boom preset",  {35, 30, 75, 20, 60, 10, 0, 100}},
    {"trap slide preset", {55, 25, 85, 70, 45, 25, 20, 100}},
    {"no punch, clean",   {0, 30, 50, 0, 100, 0, 0, 100}},
    {"max everything",    {100, 100, 100, 100, 100, 100, 100, 100}},
    {"max drive, dark",   {60, 10, 70, 100, 0, 50, 0, 100}},
    {"short punch",       {100, 0, 40, 40, 80, 0, 50, 90}},
};
static const int NOTES[] = {24, 28, 33, 36, 40, 45, 48, 52, 57, 60, 67, 72, 84};   // C1 .. C6

// |DFT| at one frequency over x[from, from+n), Hann window.
static double dft_mag(const std::vector<double>& x, size_t from, size_t n, double hz) {
    double re = 0, im = 0, w = 2 * PI * hz / RATE;
    for (size_t i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * cos(2 * PI * i / (n - 1));
        re += x[from + i] * h * cos(w * i);
        im -= x[from + i] * h * sin(w * i);
    }
    return sqrt(re * re + im * im);
}

// The strongest frequency between lo and hi, refined by golden-section search on the windowed DFT.
static double peak_hz(const std::vector<double>& x, size_t from, size_t n, double lo, double hi) {
    int steps = 160;
    double best = lo, best_mag = -1;
    for (int i = 0; i <= steps; ++i) {
        double f = lo * pow(hi / lo, (double)i / steps);
        double m = dft_mag(x, from, n, f);
        if (m > best_mag) { best_mag = m; best = f; }
    }
    double a = best * pow(hi / lo, -1.0 / steps), b = best * pow(hi / lo, 1.0 / steps);
    const double g = 0.6180339887;
    for (int it = 0; it < 40; ++it) {
        double c = b - g * (b - a), d = a + g * (b - a);
        if (dft_mag(x, from, n, c) > dft_mag(x, from, n, d)) b = d; else a = c;
    }
    return 0.5 * (a + b);
}

static double rms(const std::vector<double>& x, size_t from, size_t n) {
    double s = 0;
    if (from >= x.size()) return 0;
    if (from + n > x.size()) n = x.size() - from;
    for (size_t i = 0; i < n; ++i) s += x[from + i] * x[from + i];
    return n ? sqrt(s / n) : 0;
}

// Frequency of the note's first half cycle: the wave starts at zero going up; its first downward zero crossing
// ends the first half cycle.
static double first_cycle_hz(const std::vector<double>& x, size_t start) {
    for (size_t i = start + 1; i < x.size(); ++i)
        if (x[i - 1] > 0 && x[i] <= 0) {
            double t = (i - 1) + x[i - 1] / (x[i - 1] - x[i]) - start;
            return RATE / (2 * t);
        }
    return 0;
}

// In-place radix-2 FFT.
static void fft(std::vector<double>& re, std::vector<double>& im) {
    size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double w = -2 * PI / len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) {
                double c = cos(w * k), s = sin(w * k);
                double ur = re[i + k], ui = im[i + k];
                double vr = re[i + k + len / 2] * c - im[i + k + len / 2] * s;
                double vi = re[i + k + len / 2] * s + im[i + k + len / 2] * c;
                re[i + k] = ur + vr; im[i + k] = ui + vi;
                re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
            }
    }
}

// Share of energy (dB) that is not on a harmonic of `hz` (and not on the octave below when sub is in).
static double off_harmonic_db(const std::vector<double>& x, size_t from, double hz, bool sub) {
    const size_t n = 65536;
    std::vector<double> re(n), im(n, 0.0);
    for (size_t i = 0; i < n; ++i) {
        double w = 0.35875 - 0.48829 * cos(2 * PI * i / (n - 1)) + 0.14128 * cos(4 * PI * i / (n - 1)) - 0.01168 * cos(6 * PI * i / (n - 1));
        re[i] = x[from + i] * w;   // Blackman-Harris: low leakage
    }
    fft(re, im);
    double bin = RATE / n, on = 0, off = 0;
    double base = sub ? hz / 2 : hz;
    for (size_t k = 1; k < n / 2; ++k) {
        double f = k * bin, e = re[k] * re[k] + im[k] * im[k];
        double h = f / base, near = fabs(h - floor(h + 0.5)) * base;
        if (near <= 6 * bin) on += e; else off += e;
    }
    return 10 * log10((off + 1e-30) / (on + off + 1e-30));
}

static void set_values(Engine& e, const int* v) { for (int i = 0; i < VALUES; ++i) e.values[i] = v[i]; }

static void test_note(const Setting& s, int midi, int velocity_midi) {
    char where[96];
    snprintf(where, sizeof where, "%s, note %d, vel %d", s.name, midi, velocity_midi);
    Engine e;
    set_values(e, s.v);
    double hz = note_hz(midi);
    unsigned step = step_of(hz);
    int velocity = velocity_midi << 24;
    std::vector<double> x;
    // Before any note: silence, also when handed over fresh.
    e.block(step, velocity, OP1F_VOICE_FRESH, x);
    for (int b = 0; b < 4; ++b) e.block(step, velocity, 0, x);
    double before = 0;
    for (double v : x) before = fabs(v) > before ? fabs(v) : before;
    check(before == 0, "silent before note", where, before);
    x.clear();
    // The note, held for as long as the engine's own decay needs (firmware sustain would hold it).
    double t60 = 0.15 * pow(20.0 / 0.15, s.v[DECAY] / 100.0);
    size_t frames = (size_t)((2.0 * t60 + 0.6) * RATE);
    long long most = e.block(step, velocity, OP1F_VOICE_BEGINS, x);
    while (x.size() < frames) { long long m = e.block(step, velocity, 0, x); if (m > most) most = m; }
    // Sounding.
    double loud = rms(x, 0, (size_t)(0.1 * RATE));
    check(loud > 0.01, "sounds after note", where, loud);
    // No hard clipping: the output's clamp is 2^20 << 11; nothing may reach it.
    double peak = most / 2147483648.0;
    check(most < ((long long)OUT_MOST << 11), "no clipping", where, peak);
    check(peak < 0.98, "peak below 0.98 FS", where, peak);
    // Pitch: fundamental measured after the punch has settled.
    double tau = 0.0015 * pow(40.0, s.v[PUNCH_TIME] / 100.0);
    size_t from = (size_t)((0.05 + 10 * tau) * RATE);
    size_t n = (size_t)(0.3 * RATE);
    if (n < (size_t)(12 * RATE / hz)) n = (size_t)(12 * RATE / hz);
    double got = peak_hz(x, from, n, hz * 0.8, hz * 1.25);
    double cents = 1200 * log2(got / hz);
    check(fabs(cents) < 3, "pitch tracks note (cents)", where, cents);
    // DC: mean over the steady part (Hann-weighted, so a part cycle at either edge or the decay does not read as
    // DC) and plain mean over the whole note.
    double mean = 0, weight = 0;
    for (size_t i = 0; i < n; ++i) { double h = 0.5 - 0.5 * cos(2 * PI * i / (n - 1)); mean += x[from + i] * h; weight += h; }
    mean /= weight;
    // (With sub and drive all the way up the clip is lopsided: a little is left.)
    check(fabs(mean) < 0.008, "DC near zero (steady)", where, mean);
    double whole = 0;
    for (double v : x) whole += v;
    whole /= x.size();
    check(fabs(whole) < 0.002, "DC near zero (whole note)", where, whole);
    // The engine's own decay reaches near silence: the last 50 ms at least 60 dB under the first 100 ms.
    double tail = rms(x, x.size() - (size_t)(0.05 * RATE), (size_t)(0.05 * RATE));
    double drop = 20 * log10((tail + 1e-12) / loud);
    check(drop < -60, "decays to near silence (dB)", where, drop);
    if (midi == 24 || midi == 45 || midi == 72)
        printf("  %-40s peak %.3f  pitch %+.2f c  DC %+.5f  tail %.0f dB\n", where, peak, cents, whole, drop);
}

// The punch: with punch on, the first half cycle is clearly faster than the note; with punch 0 it is the note.
static void test_punch(int midi) {
    char where[64];
    double hz = note_hz(midi);
    double ratio[3];
    const int punches[3] = {0, 50, 100};
    for (int p = 0; p < 3; ++p) {
        Engine e;
        int v[8] = {punches[p], 60, 80, 0, 100, 0, 0, 100};
        set_values(e, v);
        std::vector<double> x;
        e.block(step_of(hz), 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, x);
        while (x.size() < (size_t)(0.5 * RATE)) e.block(step_of(hz), 100 << 24, 0, x);
        ratio[p] = first_cycle_hz(x, 0) / hz;
    }
    snprintf(where, sizeof where, "note %d", midi);
    // With punch 0 the first half cycle is the note's, give or take the DC filter's small phase lead on the
    // lowest notes; with punch it is clearly shorter (the pitch starts higher).
    check(fabs(ratio[0] - 1) < 0.15, "punch 0: first half cycle ~ note", where, ratio[0]);
    check(ratio[1] > 1.5 * ratio[0], "punch 50: pitch starts high", where, ratio[1] / ratio[0]);
    check(ratio[2] > ratio[1] + 0.2, "punch 100 starts higher", where, ratio[2]);
    printf("  punch, note %2d: first half cycle / note = %.2f (punch 0), %.2f (50), %.2f (100)\n", midi, ratio[0], ratio[1], ratio[2]);
}

// Velocity adds a little punch.
static void test_velocity() {
    double hz = note_hz(36), r[2];
    const int vel[2] = {20, 127};
    for (int i = 0; i < 2; ++i) {
        Engine e;
        int v[8] = {60, 40, 80, 0, 100, 0, 0, 100};
        set_values(e, v);
        std::vector<double> x;
        e.block(step_of(hz), vel[i] << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, x);
        while (x.size() < (size_t)(0.3 * RATE)) e.block(step_of(hz), vel[i] << 24, 0, x);
        r[i] = first_cycle_hz(x, 0) / hz;
    }
    check(r[1] > r[0] + 0.05, "harder note punches more", "note 36", r[1] - r[0]);
    printf("  velocity: first half cycle / note = %.2f (vel 20), %.2f (vel 127)\n", r[0], r[1]);
}

// Aliasing: heavy drive on low and high notes, nearly steady (long decay, no punch left): energy off the harmonics.
static void test_alias(int midi, int sub) {
    char where[64];
    snprintf(where, sizeof where, "note %d, drive 100, sub %d", midi, sub);
    double hz = note_hz(midi);
    Engine e;
    int v[8] = {40, 20, 100, 100, 100, 0, sub, 100};
    set_values(e, v);
    std::vector<double> x;
    e.block(step_of(hz), 127 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, x);
    while (x.size() < (size_t)(0.3 * RATE) + 65536) e.block(step_of(hz), 127 << 24, 0, x);
    double db = off_harmonic_db(x, (size_t)(0.3 * RATE), hz, sub > 0);
    check(db < -60, "no aliasing (off-harmonic dB)", where, db);
    printf("  alias, %-26s energy off the harmonics %.1f dB\n", where, db);
}

// Glide / legato: the firmware moves `step` with no new note event. The engine must follow, with no click.
static void test_slide() {
    Engine e;
    int v[8] = {55, 25, 100, 70, 45, 25, 20, 80};
    set_values(e, v);
    std::vector<double> x;
    double a = note_hz(36), b = note_hz(43);
    e.block(step_of(a), 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, x);
    while (x.size() < (size_t)(0.4 * RATE)) e.block(step_of(a), 100 << 24, 0, x);
    size_t at = x.size();
    for (int i = 0; i < 40; ++i) {   // a 58 ms glide, block by block
        double f = a * pow(b / a, (i + 1) / 40.0);
        e.block(step_of(f), 100 << 24, 0, x);
    }
    while (x.size() < at + (size_t)(0.6 * RATE)) e.block(step_of(b), 100 << 24, 0, x);
    double got = peak_hz(x, at + (size_t)(0.15 * RATE), (size_t)(0.3 * RATE), b * 0.8, b * 1.25);
    double cents = 1200 * log2(got / b);
    check(fabs(cents) < 3, "slide reaches new note (cents)", "36 -> 43", cents);
    double jump = 0;
    for (size_t i = at - 64; i < at + 40 * 128; ++i) { double d = fabs(x[i] - x[i - 1]); if (d > jump) jump = d; }
    double usual = 0;
    for (size_t i = at - 20000; i < at - 64; ++i) { double d = fabs(x[i] - x[i - 1]); if (d > usual) usual = d; }
    check(jump < usual * 1.5 + 0.002, "slide has no click", "36 -> 43", jump);
    printf("  slide 36 -> 43: lands %+.2f cents, largest step %.4f (steady %.4f)\n", cents, jump, usual);
}

// A note played over a sounding one (mono without legato): no jump in the wave.
static void test_retrigger() {
    Engine e;
    int v[8] = {40, 30, 80, 20, 70, 0, 0, 80};
    set_values(e, v);
    std::vector<double> x;
    double a = note_hz(36);
    e.block(step_of(a), 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, x);
    while (x.size() < (size_t)(0.3 * RATE)) e.block(step_of(a), 100 << 24, 0, x);
    size_t at = x.size();
    e.block(step_of(note_hz(40)), 100 << 24, OP1F_VOICE_BEGINS, x);
    double jump = fabs(x[at] - x[at - 1]);
    double usual = 0;
    for (size_t i = at - 2000; i < at; ++i) { double d = fabs(x[i] - x[i - 1]); if (d > usual) usual = d; }
    // The punch starts the new note at up to 2.6 times its pitch, so its slope is that much steeper.
    check(jump < usual * 3 + 0.002, "retrigger has no jump", "36 then 40", jump);
}

// ---------------------------------------------------------------- the demo

static void put32(FILE* f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc(v >> 24, f); }
static void put16(FILE* f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

// A short line: four bars of the clean preset, four of the trap preset with slides. The firmware's part is
// approximated here: a quick attack, full sustain, a release, velocity loudness and an exponential glide.
static void demo(const char* path) {
    struct Note { int midi; double beats; int slide; int vel; };
    static const Note clean[] = {
        {28, 1.5, 0, 110}, {28, 0.5, 0, 80}, {0, 1, 0, 0}, {31, 1, 0, 100},
        {33, 2, 0, 120}, {26, 1, 0, 90}, {28, 1, 0, 100},
        {28, 1.5, 0, 110}, {35, 0.5, 0, 90}, {33, 1, 0, 100}, {31, 1, 0, 100},
        {28, 3, 0, 120}, {0, 1, 0, 0}};
    static const Note trap[] = {
        {28, 1, 0, 120}, {28, 0.5, 0, 90}, {40, 0.5, 1, 110}, {28, 1, 1, 110}, {0, 1, 0, 0},
        {31, 0.75, 0, 120}, {33, 0.75, 1, 110}, {35, 0.5, 1, 100}, {28, 2, 0, 127},
        {28, 1, 0, 120}, {0, 0.5, 0, 0}, {26, 0.5, 0, 100}, {28, 1, 0, 110}, {38, 1, 1, 110},
        {40, 1, 0, 127}, {35, 1, 1, 110}, {28, 2, 1, 120}};
    const double bpm = 140, beat = 60.0 / bpm;
    std::vector<double> mix;
    for (int part = 0; part < 2; ++part) {
        const Note* line = part ? trap : clean;
        int count = part ? (int)(sizeof trap / sizeof trap[0]) : (int)(sizeof clean / sizeof clean[0]);
        const Setting& s = SETTINGS[part ? 2 : 1];
        double release = part ? 0.25 : 1.2, glide = 0.06;
        Engine e;
        set_values(e, s.v);
        std::vector<double> x;
        unsigned events = OP1F_VOICE_FRESH;
        double hz = 41.2, target = hz, env = 0, vel_gain = 0;
        int held = 0;
        for (int i = 0; i < count; ++i) {
            const Note& nt = line[i];
            size_t end = x.size() + (size_t)(nt.beats * beat * RATE);
            if (nt.midi) {
                target = note_hz(nt.midi);
                if (!nt.slide || !held) { hz = target; events |= OP1F_VOICE_BEGINS; }
                vel_gain = 0.4 + 0.6 * nt.vel / 127.0;
                held = 1;
            } else held = 0;
            size_t gate_end = end - (size_t)(0.02 * RATE);
            int next_slides = i + 1 < count && line[i + 1].slide && line[i + 1].midi;
            while (x.size() < end) {
                std::vector<double> b;
                hz *= pow(target / hz, 1.0 - exp(-128.0 / RATE / (glide / 3)));
                e.block(step_of(hz), (nt.vel ? nt.vel : 100) << 24, events, b);
                events = 0;
                bool gate = held && (x.size() < gate_end || next_slides);
                for (double v : b) {
                    if (gate) env += (1 - env) * 0.02;
                    else env *= exp(-6.9 / (release * RATE));
                    x.push_back(v * env * vel_gain);
                }
            }
        }
        for (int k = 0; k < (int)(1.5 * RATE); k += 128) { std::vector<double> b; e.block(step_of(hz), 100 << 24, 0, b); for (double v : b) { env *= exp(-6.9 / (release * RATE)); x.push_back(v * env * vel_gain); } }
        mix.insert(mix.end(), x.begin(), x.end());
    }
    double most = 0;
    for (double v : mix) most = fabs(v) > most ? fabs(v) : most;
    double gain = most > 0 ? 0.89 / most : 1;   // normalise to -1 dB
    FILE* f = fopen(path, "wb");
    if (!f) { printf("  could not write %s\n", path); ++failures; return; }
    unsigned n = (unsigned)mix.size();
    fwrite("RIFF", 1, 4, f); put32(f, 36 + 2 * n); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 1); put32(f, 88200); put32(f, 88200 * 2); put16(f, 2); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, 2 * n);
    for (double v : mix) { int s = (int)lrint(v * gain * 32767); put16(f, (unsigned)(s & 0xffff)); }
    fclose(f);
    printf("  demo: %s, %.1f s at 88,200 Hz, 16-bit mono\n", path, n / RATE);
}

// The page while a note rings: its values, and how much it paints. Pictures go to `path` when given.
static void test_page(const char* path) {
    Engine e;
    for (int i = 0; i < VALUES; ++i) e.values[i] = page_values[i];
    int canvas;
    Op1fFrame f = {40, 0, 1000, 0, 0, 0, 0, &op1f_card_clawd_808_bass, 0, &canvas};
    bass808_shown(0, OP1F_SHOWN_UP);
    std::vector<double> sound;
    e.block(step_of(note_hz(36)), 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, sound);
    page_texts.clear();
    for (int shift = 0; shift < 2; ++shift) {
        page_shot(bass808_frame, f, 0);
        for (int k = 0; k < 8; ++k) {
            for (int b = 0; b < 11; ++b) e.block(step_of(note_hz(36)), 100 << 24, 0, sound);
            f.ms += 16;
            page_shot(bass808_frame, f, path && k == 7 ? (std::string(path) + (shift ? "_shift.page" : ".page")).c_str() : 0);
        }
        f.shift = 1;
    }
    check(page_says("punch time") && page_says("60") && page_says("click") && page_says("80"), "page", "names and values", 0);
    const int worst = page_worst(bass808_frame, f, 200);
    check(worst > 20 && worst <= PAGE_CALLS_MOST, "page", "paint calls a picture", worst);
    printf("page: at most %d paint calls a picture\n", worst);
}

int main(int argc, char** argv) {
    printf("808 bass host test (computer only; nothing here was run on an OP-1 Field)\n");
    printf("notes, across the keyboard and seven settings:\n");
    for (const Setting& s : SETTINGS)
        for (int midi : NOTES) {
            test_note(s, midi, 100);
            if (midi == 36) test_note(s, midi, 1);
        }
    printf("punch:\n");
    for (int midi : {24, 36, 48, 60}) test_punch(midi);
    test_velocity();
    printf("aliasing:\n");
    for (int midi : {24, 28, 36, 48, 60, 72, 84}) test_alias(midi, 0);
    test_alias(36, 100);
    printf("glide and retrigger:\n");
    test_slide();
    test_retrigger();
    if (argc > 1) demo(argv[1]);
    test_page(argc > 2 ? argv[2] : 0);
    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
