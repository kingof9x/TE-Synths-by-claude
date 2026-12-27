// Host test of blot's render, compiled for the PC (32-bit: open-field's header holds the unit's 32-bit layouts).
// It compiles blot/blot.cpp itself (OP1F_HOST, BLOT_ENGINE_ONLY: the render, its C oscillator, no page) and checks:
//   1. silence until a note begins, and after a voice is handed anew;
//   2. a few notes (an acid line, both presets, the defaults) sound: not silent, no clipping;
//   3. every value at its ends and middle (3^8 settings) over low, middle and high notes keeps the filter's states in
//      range and the output inside the Q1.31 word;
//   4. the shift-and-subtract division gives the same quotient as a real division for every divisor render uses;
//   5. with BLOT_WITH_REF: the render matches op1r's original blot (its C path) sample for sample.
// It writes blot/test/out/blot_demo.wav (88,200 Hz, the acid line) to listen to.
// What it cannot check: anything on the unit (the Blackfin assembly oscillator, the cost in cycles, the page).
//
// Copyright (C) 2026 the op1-acid contributors. GPL-3.0-or-later (see blot/NOTICE).

#define OP1F_HOST 1
#define BLOT_ENGINE_ONLY 1
#include "../blot.cpp"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#ifdef BLOT_WITH_REF
extern "C" void ref_reset(void);
extern "C" void ref_note_on(int voice, int midi_velocity);
extern "C" void ref_render(int voice, int16_t* out, const int16_t* params, int32_t step);
#endif

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const double FULL = 2147483648.0;
static const int CLIP_LEVEL = (int)(0.999 * 2147483648.0);       // a sample at or past this counts as clipped

struct Player {
    alignas(32) unsigned char memory[VOICE_BYTES];
    int out[FRAMES];
    int values[VALUES];
    Op1fVoiceBlock block;
    Player() { reset(); }
    void reset() {
        memset(memory, 0, sizeof memory);
        memset(&block, 0, sizeof block);
        block.bytes = 52; block.frames = FRAMES; block.rate = 88200;
        block.out = out; block.values = values; block.state = memory;
    }
    void render(unsigned events, int midi_note, int midi_velocity) {
        block.events = events;
        block.step = step_of(midi_note);
        block.velocity = midi_velocity << 24;
        blot_render(&block);
    }
    const Voice* voice() const { return (const Voice*)memory; }
    static unsigned step_of(double midi_note) {
        double hz = 440.0 * pow(2.0, (midi_note - 69.0) / 12.0);
        return (unsigned)(hz * 4294967296.0 / 88200.0 + 0.5);
    }
};

struct Stats {
    double peak = 0, sum2 = 0; long long n = 0, clipped = 0;
    void add(const int* out) {
        for (int k = 0; k < FRAMES; ++k) {
            double a = fabs((double)out[k]);
            if (a > peak) peak = a;
            sum2 += a * a; ++n;
            if (out[k] >= CLIP_LEVEL || out[k] <= -CLIP_LEVEL) ++clipped;
        }
    }
    double rms() const { return n ? sqrt(sum2 / n) / FULL : 0; }
    double peak_fs() const { return peak / FULL; }
};

static void set(int* v, const int* from) { for (int i = 0; i < VALUES; ++i) v[i] = from[i]; }

// ---------------------------------------------------------------- 1. silence until a note
static void test_silence() {
    Player p;
    static const int defaults[VALUES] = {9000, 22000, 18000, 9000, 0, 20000, 0, 32767};
    set(p.values, defaults);
    p.render(OP1F_VOICE_FRESH, 45, 90);
    bool quiet = true;
    for (int k = 0; k < FRAMES; ++k) quiet &= p.out[k] == 0;
    for (int b = 0; b < 10; ++b) { p.render(0, 45, 90); for (int k = 0; k < FRAMES; ++k) quiet &= p.out[k] == 0; }
    CHECK(quiet, "a voice handed anew must stay silent until OP1F_VOICE_BEGINS");
    p.render(OP1F_VOICE_BEGINS, 45, 90);
    bool sound = false;
    for (int b = 0; b < 4; ++b) { p.render(0, 45, 90); for (int k = 0; k < FRAMES; ++k) sound |= p.out[k] != 0; }
    CHECK(sound, "a note must sound after OP1F_VOICE_BEGINS");
    p.render(OP1F_VOICE_FRESH, 45, 90);
    quiet = true;
    for (int k = 0; k < FRAMES; ++k) quiet &= p.out[k] == 0;
    CHECK(quiet, "OP1F_VOICE_FRESH must silence the voice again until the next note");
    Op1fVoiceBlock none = p.block;
    none.state = 0;
    for (int k = 0; k < FRAMES; ++k) p.out[k] = 12345;
    blot_render(&none);
    quiet = true;
    for (int k = 0; k < FRAMES; ++k) quiet &= p.out[k] == 0;
    CHECK(quiet, "no voice memory: render must write silence");
    printf("1. silence until a note, and after a fresh hand-over: %s\n", failures ? "problems above" : "ok");
}

// ---------------------------------------------------------------- 2. a few notes
struct Step { int note; int velocity; bool slide; };
// a 16-step acid line (A minor-ish), accents at velocity 110, slides as legato notes
static const Step LINE[16] = {
    {33, 90, false}, {45, 110, false}, {33, 90, false}, {36, 90, true}, {48, 110, false}, {33, 90, false}, {43, 90, true}, {45, 90, false},
    {33, 110, false}, {33, 90, false}, {40, 90, true}, {41, 110, false}, {33, 90, false}, {45, 90, true}, {36, 110, false}, {38, 90, false}};

static void write_wav(const char* path, const short* data, size_t n) {
    FILE* f = fopen(path, "wb");
    if (!f) { printf("(could not write %s)\n", path); return; }
    unsigned rate = 88200, bytes = (unsigned)(n * 2);
    unsigned header[11] = {0x46464952u, 36u + bytes, 0x45564157u, 0x20746d66u, 16u, 0x00010001u, rate, rate * 2u, 0x00100002u, 0x61746164u, bytes};
    fwrite(header, 4, 11, f);
    fwrite(data, 2, n, f);
    fclose(f);
}

// Plays the line at 125 BPM, 16ths: a note's key is down for 60 % of its step (a slide's for the whole, so the next
// note is legato). The unit's amp envelope is mimicked for the WAV only: full while the key is down, a 5 ms fade after.
static Stats play_line(const int* values, const char* name, std::vector<short>* wav) {
    Player p;
    set(p.values, values);
    Stats s;
    const int step_blocks = (int)(88200.0 * 60.0 / 125.0 / 4.0 / FRAMES + 0.5);    // ~83 blocks per 16th
    p.render(OP1F_VOICE_FRESH, LINE[0].note, LINE[0].velocity);
    double amp = 0;
    for (int round = 0; round < 2; ++round)
        for (int i = 0; i < 16; ++i) {
            const Step& st = LINE[i];
            int down = st.slide ? step_blocks : (step_blocks * 6) / 10;
            for (int b = 0; b < step_blocks; ++b) {
                unsigned ev = b == 0 ? (unsigned)OP1F_VOICE_BEGINS : 0u;
                if (b == down) ev |= (unsigned)OP1F_VOICE_ENDS;
                p.render(ev, st.note, st.velocity);
                s.add(p.out);
                if (wav)
                    for (int k = 0; k < FRAMES; ++k) {
                        double target = b < down ? 1.0 : 0.0;
                        amp += (target - amp) * (target > amp ? 0.05 : 0.0023);
                        wav->push_back((short)(p.out[k] / 65536.0 * amp));
                    }
            }
        }
    printf("   %-8s peak %.3f of full scale, rms %.3f, clipped samples %lld\n", name, s.peak_fs(), s.rms(), s.clipped);
    CHECK(s.rms() > 0.01, "%s: the line is (nearly) silent", name);
    CHECK(s.clipped == 0, "%s: %lld samples clipped", name, s.clipped);
    return s;
}

static int knob_words_of(const char* path, int* out) {   // the "knobs" of a preset file: eight words
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    char text[4096];
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    const char* k = strstr(text, "\"knobs\"");
    if (!k) return 0;
    k = strchr(k, '[');
    for (int i = 0; i < VALUES; ++i) { out[i] = (int)strtol(k + 1, (char**)&k, 10); }
    return 1;
}

static void test_notes(const char* here, const char* out_dir) {
    printf("2. a few notes (two rounds of a 16-step acid line, 125 BPM):\n");
    static const int defaults[VALUES] = {9000, 22000, 18000, 9000, 0, 20000, 0, 32767};
    std::vector<short> wav;
    play_line(defaults, "defaults", &wav);
    const char* names[2] = {"acid", "rubber"};
    for (int i = 0; i < 2; ++i) {
        char path[1024];
        snprintf(path, sizeof path, "%s/../%s.json", here, names[i]);
        int knobs[VALUES];
        if (!knob_words_of(path, knobs)) { CHECK(false, "cannot read %s", path); continue; }
        play_line(knobs, names[i], &wav);
    }
    // the loudest corner: everything up
    static const int loud[VALUES] = {32767, 32767, 32767, 32767, 32767, 32767, 0, 32767};
    play_line(loud, "all up", nullptr);
    char path[1024];
    snprintf(path, sizeof path, "%s/blot_demo.wav", out_dir);
    write_wav(path, wav.data(), wav.size());
    printf("   wrote %s (%.1f s)\n", path, wav.size() / 88200.0);
}

// ---------------------------------------------------------------- 3. every value at its ends
static void test_extremes() {
    static const int points[3] = {0, 16384, 32767};
    static const int notes[3] = {12, 57, 120};
    long long settings = 0, railed = 0;
    i32 worst_state = 0;
    double worst_peak = 0;
    bool bad = false;
    for (int code = 0; code < 6561; ++code) {
        int values[VALUES], c = code;
        for (int i = 0; i < VALUES; ++i) { values[i] = points[c % 3]; c /= 3; }
        for (int ni = 0; ni < 3; ++ni) {
            Player p;
            set(p.values, values);
            p.render(OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS, notes[ni], ni == 1 ? 120 : 64);
            Stats s;
            for (int b = 0; b < 40; ++b) {
                p.render(b == 20 ? (unsigned)OP1F_VOICE_BEGINS : 0u, notes[ni], 120);
                s.add(p.out);
                const Voice* v = p.voice();
                for (int i = 0; i < 4; ++i) { i32 a = v->b.y[i] < 0 ? -v->b.y[i] : v->b.y[i]; if (a > worst_state) worst_state = a; }
                i32 h = v->b.hp < 0 ? -v->b.hp : v->b.hp;
                if (h > worst_state) worst_state = h;
                if (v->env < 0 || v->env > (1 << 24)) bad = true;
            }
            if (s.peak_fs() > worst_peak) worst_peak = s.peak_fs();
            if (s.clipped) ++railed;
            ++settings;
        }
    }
    CHECK(worst_state < AC_STATE_MAX, "a ladder state reached %d (bound %d)", worst_state, AC_STATE_MAX);
    CHECK(!bad, "the filter envelope left its range");
    printf("3. %lld settings (every value at 0, middle, top; notes 12, 57, 120): largest filter state %.2fx full scale "
           "(bound 16x), loudest peak %.3f of full scale, %lld settings touch the top of the output (drive or all up)\n",
           settings, worst_state / 1048576.0, worst_peak, railed);
}

// ---------------------------------------------------------------- 4. the division
static void test_division() {
    long long wrong = 0;
    for (u32 d = 1; d < 65536u; ++d) if (udiv(1u << 29, d) != (1u << 29) / d) ++wrong;
    for (u32 tau = 1; tau <= 2000u; ++tau) if (udiv(1342177280u, 882u * tau) != 1342177280u / (882u * tau)) ++wrong;
    CHECK(wrong == 0, "udiv differs from division in %lld cases", wrong);
    printf("4. the shift-and-subtract division matches real division for every divisor render uses: %s\n", wrong ? "NO" : "ok");
}

// ---------------------------------------------------------------- 5. the original
#ifdef BLOT_WITH_REF
static void test_reference() {
    static const int settings[][7] = {        // cutoff, reso, env mod, decay, wave, accent, drive
        {9000, 22000, 18000, 9000, 0, 20000, 0}, {6000, 27000, 20000, 8000, 0, 20000, 4000}, {11000, 14000, 12000, 14000, 32767, 12000, 14000},
        {0, 0, 0, 0, 0, 1, 0}, {32767, 32767, 32767, 32767, 32767, 32767, 32767}, {20000, 32767, 5000, 2000, 16000, 30000, 32767},
        {3000, 30000, 32767, 32767, 8000, 32767, 20000}, {16384, 16384, 16384, 16384, 16384, 16384, 16384}};
    static const int notes[] = {0, 24, 33, 45, 57, 69, 81, 96, 108, 127};
    long long compared = 0, differ = 0;
    for (const auto& s : settings)
        for (int note : notes)
            for (int velocity : {64, 100, 127}) {
                Player p;
                int values[VALUES] = {s[0], s[1], s[2], s[3], s[4], s[5], s[6], 32767};
                set(p.values, values);
                int16_t params[8] = {(int16_t)s[0], (int16_t)s[1], (int16_t)s[2], (int16_t)s[3], 0, (int16_t)s[4], (int16_t)s[5], (int16_t)s[6]};
                ref_reset();
                int16_t ref[FRAMES];
                bool said = false;
                for (int b = 0; b < 120; ++b) {
                    unsigned ev = 0;
                    int n = note;
                    if (b == 0) ev = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
                    if (b == 60) { ev = OP1F_VOICE_BEGINS; n = note > 120 ? note - 5 : note + 5; }   // a legato second note
                    if (b >= 60) n = note > 120 ? note - 5 : note + 5;
                    if (ev & OP1F_VOICE_BEGINS) ref_note_on(0, velocity);
                    p.render(ev, n, velocity);
                    ref_render(0, ref, params, (int32_t)Player::step_of(n));
                    long long before = differ;
                    for (int k = 0; k < FRAMES; ++k) { ++compared; if (p.out[k] != (int)ref[k] * 65536) ++differ; }
                    if (getenv("BLOT_DEBUG") && differ != before && !said && (said = true))
                        printf("   first difference: setting %d %d %d %d %d %d %d, note %d, velocity %d, block %d\n", s[0], s[1], s[2], s[3], s[4], s[5], s[6], note, velocity, b);
                }
            }
    CHECK(differ == 0, "%lld of %lld samples differ from op1r's blot", differ, compared);
    printf("5. against op1r's original blot (its C path): %lld samples compared, %lld differ\n", compared, differ);
}
#endif

int main(int argc, char** argv) {
    const char* here = argc > 1 ? argv[1] : ".";
    const char* out_dir = argc > 2 ? argv[2] : ".";
    printf("blot host test (blot/blot.cpp's render on the PC; C oscillator in place of blot_dsp.s)\n");
    test_silence();
    test_notes(here, out_dir);
    test_extremes();
    test_division();
#ifdef BLOT_WITH_REF
    test_reference();
#else
    printf("5. against op1r's original blot: skipped (run with --op1r-src)\n");
#endif
    printf(failures ? "FAILED: %d check(s)\n" : "PASSED\n", failures);
    return failures ? 1 : 0;
}
