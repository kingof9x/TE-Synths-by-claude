// SPDX-License-Identifier: MIT
// The computer-side test of 808 drums: drums808.cpp built for a computer (32-bit, OP1F_HOST, as open-field's own host
// tests), its render driven the way the base drives it. Build and run (any 32-bit C++11 compiler), from drums808/:
//
//   zig c++ -target x86-windows-gnu -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -I ../common -o tests/host_test.exe tests/host_test.cpp
//   tests/host_test.exe out/beat.wav
//
// It checks every key at a soft and a hard velocity (sounds, never reaches full scale, ends by itself in reasonable
// time), the knobs at their ends, the cowbell's two tones, the open hat choked by a closed hat and cut by the unit,
// a voice handed over fresh, and the page; then writes a short beat to the WAV file given. It proves the sound code
// behaves on a computer; it says nothing of the OP-1 Field itself.

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "../drums808.cpp"
#include "host/page.h"

extern "C" const Op1fCard op1f_card_clawd_808_drums = {};

// The base's helpers the frame function calls, stood in for.
static int stand_ins;
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { ++stand_ins; return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}

static int failures, checks;
static void check(bool ok, const char* what) {
    ++checks;
    if (!ok) { ++failures; printf("FAIL: %s\n", what); }
}

enum { RATE = 88200, MID = 0x40000000 };

struct Settings { int pitch = 0, start = MID, end = MID, fade = MID, gain = MID, pan = MID; };

struct Player {
    unsigned char mem[OP1F_DRUM_VOICES][VOICE_BYTES];
    int values[OP1F_DRUM_VOICES][8];
    unsigned key[OP1F_DRUM_VOICES];
    int velocity[OP1F_DRUM_VOICES];
    unsigned pending[OP1F_DRUM_VOICES];
    bool sounding[OP1F_DRUM_VOICES];
    Player() { memset(this, 0, sizeof *this); for (int v = 0; v < 8; ++v) pending[v] = OP1F_VOICE_FRESH; }
    void strike(int v, unsigned k, int vel, const Settings& s = Settings()) {
        int* x = values[v];
        x[0] = s.pitch; x[1] = s.start; x[2] = s.end; x[3] = 1 << 29; x[4] = 0; x[5] = s.pan; x[6] = s.fade; x[7] = s.gain;
        key[v] = k; velocity[v] = vel; pending[v] |= OP1F_VOICE_BEGINS; sounding[v] = true;
    }
    unsigned render(int v, int* out, unsigned slot = 0) {
        Op1fDrumVoiceBlock b;
        b.bytes = sizeof b; b.slot = slot; b.voice = (unsigned)v; b.frames = 128; b.rate = RATE;
        b.out = out; b.values = values[v];
        // the unit's step: 2^27 times 2^(pitch / 12), here by the semitone only
        b.step = (unsigned)(134217728.0 * pow(2.0, (values[v][0] >> 25) / 12.0));
        b.velocity = velocity[v]; b.events = pending[v]; b.period = 0; b.playing = 0; b.state = mem[v]; b.key = key[v];
        pending[v] = 0;
        unsigned r = drums808_render(&b);
        sounding[v] = r != 0;
        return r;
    }
};

static const int SOFT = 0x10000000, HARD = 0x7f000000;
static const int LIMITS_S[KEYS] = {12, 6, 3, 4, 3, 3, 3, 2, 3, 2, 2, 2, 5, 5, 4, 3, 3, 3, 4, 2, 2, 5, 10, 5};

struct Result { double peak, seconds, rms; bool ended, clamped; };

static Result play(unsigned k, int vel, const Settings& s, double max_s, short* wav = 0, long wav_frames = 0) {
    static Player p;
    p = Player();
    p.strike(0, k, vel, s);
    int out[256];
    Result r = {0, 0, 0, false, false};
    double sum = 0;
    long frames = 0, limit = (long)(max_s * RATE);
    while (frames < limit) {
        unsigned alive = p.render(0, out);
        for (int i = 0; i < 256; ++i) {
            double x = out[i] / 2147483648.0;
            if (fabs(x) > r.peak) r.peak = fabs(x);
            if (out[i] >= (32767 << 16) || out[i] <= -(32767 << 16)) r.clamped = true;
            sum += x * x;
            if (wav && frames + i / 2 < wav_frames) wav[2 * frames + i] = (short)(out[i] >> 16);
        }
        frames += 128;
        if (!alive) { r.ended = true; break; }
    }
    r.seconds = (double)frames / RATE;
    r.rms = sqrt(sum / (2.0 * frames));
    return r;
}

static double tone_level(const double* x, long n, double hz) {     // a Goertzel bin, Hann-windowed
    double w = 2 * 3.14159265358979 * hz / RATE, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (long i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * cos(2 * 3.14159265358979 * i / (n - 1));
        double s0 = x[i] * h + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    return sqrt(s1 * s1 + s2 * s2 - c * s1 * s2);
}

static void write_wav(const char* path, const short* data, long frames) {
    FILE* f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); ++failures; return; }
    unsigned bytes = (unsigned)frames * 4, rate = RATE, brate = RATE * 4, n;
    fwrite("RIFF", 1, 4, f); n = 36 + bytes; fwrite(&n, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    n = 16; fwrite(&n, 4, 1, f);
    unsigned short fmt = 1, ch = 2, align = 4, bits = 16;
    fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&brate, 4, 1, f);
    fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f); fwrite(data, 2, (size_t)frames * 2, f);
    fclose(f);
}

int main(int argc, char** argv) {
    char what[160];
    Settings mid;

    // 1. Every key, soft and hard: sounds, never at full scale, ends by itself.
    printf("key  sound          vel   peak(dBFS)  ends after\n");
    for (unsigned k = 0; k < (unsigned)KEYS; ++k) {
        for (int pass = 0; pass < 2; ++pass) {
            int vel = pass ? HARD : SOFT;
            Result r = play(k, vel, mid, LIMITS_S[k] * 2.0);
            printf("%2u   %-13s  %-4s  %6.1f      %.2f s\n", k, DEFS[k].name, pass ? "hard" : "soft", 20 * log10(r.peak + 1e-12), r.seconds);
            snprintf(what, sizeof what, "key %u (%s) %s: sounds (peak above -40 dBFS)", k, DEFS[k].name, pass ? "hard" : "soft");
            check(r.peak > 0.01, what);
            snprintf(what, sizeof what, "key %u (%s) %s: no clipping (peak under -1 dBFS, never clamped)", k, DEFS[k].name, pass ? "hard" : "soft");
            check(r.peak < 0.891 && !r.clamped, what);
            snprintf(what, sizeof what, "key %u (%s) %s: ends (render answers 0) within %d s", k, DEFS[k].name, pass ? "hard" : "soft", LIMITS_S[k]);
            check(r.ended && r.seconds <= LIMITS_S[k], what);
        }
    }

    // 2. The knobs at their ends: every key still ends, at most 15 s with the longest decay, and stays in range.
    int ends[2] = {0, 0x7fffffff};
    for (unsigned k = 0; k < (unsigned)KEYS; ++k) {
        for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) for (int f = 0; f < 2; ++f) {
            Settings s;
            s.start = ends[i]; s.end = ends[j]; s.fade = ends[f];
            s.pitch = (i ? 12 : -12) * (1 << 25);
            Result r = play(k, HARD, s, 20.0);
            snprintf(what, sizeof what, "key %u (%s) decay %d tone %d fade %d: ends within 15 s and sounds", k, DEFS[k].name, i, j, f);
            check(r.ended && r.seconds <= 15.0 && r.peak > 0.003, what);
            snprintf(what, sizeof what, "key %u (%s) decay %d tone %d fade %d: no clipping", k, DEFS[k].name, i, j, f);
            check(!r.clamped, what);
        }
    }
    {   // gain at its top on the loudest key, pan at both ends
        Settings s; s.gain = 0x7fffffff;
        double worst = 0;
        for (unsigned k = 0; k < (unsigned)KEYS; ++k) { Result r = play(k, HARD, s, 15); if (r.peak > worst) worst = r.peak; }
        printf("gain at its top: loudest peak %.1f dBFS\n", 20 * log10(worst));
        s = Settings(); s.pan = 0;
        static Player p; p = Player(); p.strike(0, 1, HARD, s);
        int out[256]; double l = 0, r = 0;
        for (int b = 0; b < 40; ++b) { p.render(0, out); for (int i = 0; i < 128; ++i) { l += fabs(out[2 * i] / 2147483648.0); r += fabs(out[2 * i + 1] / 2147483648.0); } }
        check(l > 0.1 && r == 0, "pan full left: all on the left");
    }

    // 3. The cowbell's two tones (about 540 and 800 Hz) stand out over the frequencies around them.
    {
        static double x[RATE / 4];
        static Player p; p = Player(); p.strike(0, 18, HARD);
        int out[256]; long n = 0;
        while (n + 128 <= (long)(sizeof x / sizeof x[0])) { p.render(0, out); for (int i = 0; i < 128; ++i) x[n++] = out[2 * i] / 2147483648.0; }
        double t540 = tone_level(x, n, 540), t800 = tone_level(x, n, 800);
        double between = (tone_level(x, n, 400) + tone_level(x, n, 670) + tone_level(x, n, 950)) / 3;
        printf("cowbell: 540 Hz %.1f dB, 800 Hz %.1f dB, around them (400, 670, 950 Hz) %.1f dB\n",
               20 * log10(t540), 20 * log10(t800), 20 * log10(between));
        check(t540 > 4 * between, "cowbell: 540 Hz stands 12 dB above its surroundings");
        check(t800 > 4 * between, "cowbell: 800 Hz stands 12 dB above its surroundings");
    }

    // 4. Chokes: an open hat (key 21) is cut by a closed hat (key 19) and by the pedal hat (20) on the same drum
    //    sound, not by one on another drum sound, and by the unit's own cut (OP1F_VOICE_CUT).
    for (int how = 0; how < 5; ++how) {
        static Player p; p = Player();
        int out[256];
        p.strike(0, 21, HARD);
        for (int b = 0; b < 20; ++b) p.render(0, out, 0);         // ~29 ms of open hat
        if (how == 1) p.strike(1, 19, HARD);
        if (how == 2) p.strike(1, 20, HARD);
        if (how == 3) p.strike(1, 19, HARD);                       // played on another drum sound below
        if (how == 4) p.pending[0] |= OP1F_VOICE_CUT;
        if (how >= 1) p.render(1, out, how == 3 ? 1 : 0);
        int blocks = 0;
        double tail = 0;
        while (blocks < 400 && p.render(0, out, 0)) {
            ++blocks;
            if (blocks > 3) for (int i = 0; i < 256; ++i) tail = fmax(tail, fabs(out[i] / 2147483648.0));
            if (how >= 1 && how <= 3) p.render(1, out, how == 3 ? 1 : 0);
        }
        const char* name[5] = {"alone", "closed hat", "pedal hat", "closed hat on another drum sound", "the unit's cut"};
        printf("open hat after %s: ends %.1f ms later\n", name[how], blocks * 128 * 1000.0 / RATE);
        snprintf(what, sizeof what, "open hat after %s: %s", name[how], (how == 0 || how == 3) ? "rings on (over 100 ms)" : "cut within 6 ms, no sound after 4 ms");
        if (how == 0 || how == 3) check(blocks * 128 > RATE / 10, what);
        else check(blocks <= 4 && tail < 0.001, what);
    }
    {   // a closed hat struck in the same block as the open hat does not choke it (the unit says begin together)
        static Player p; p = Player();
        int out[256];
        p.strike(1, 19, HARD); p.render(1, out);
        p.strike(0, 21, HARD);
        int blocks = 0;
        while (blocks < 400 && p.render(0, out)) ++blocks;
        check(blocks * 128 > RATE / 10, "open hat struck after a closed hat rings on");
    }

    // 5. A voice handed over without a note renders silence and answers 0.
    {
        static Player p; p = Player();
        int out[256];
        for (int i = 0; i < 256; ++i) out[i] = 12345;
        unsigned r = p.render(0, out);
        bool silent = true;
        for (int i = 0; i < 256; ++i) silent = silent && out[i] == 0;
        check(r == 0 && silent, "a fresh voice without a note: silence, answers 0");
    }

    // 6. The page: after a strike on drum sound 2, it names the sound and its four values.
    {
        static Player p; p = Player();
        int out[256];
        Settings s; s.pitch = 3 << 25;
        p.strike(0, 18, HARD, s);
        p.render(0, out, 2);
        drums808_shown(OP1F_PLACE_DRUM + 2, OP1F_SHOWN_UP);
        Op1fFrame f; memset(&f, 0, sizeof f);
        f.bytes = sizeof f; f.page = &op1f_card_clawd_808_drums; int canvas; f.canvas = &canvas;
        f.ms = 1000;
        page_shot(drums808_frame, f, 0);
        check(stand_ins == 1 && page_says("cowbell") && page_says("+3") && page_says("attack") && page_says("key 19"),
              "the page names the struck key's sound (cowbell), its key, its tune (+3) and 'attack'");
        // Struck again with the page up: the cowbell lights.
        p.strike(0, 18, HARD, s);
        p.render(0, out, 2);
        f.ms += 16;
        page_shot(drums808_frame, f, 0);
        check(seen.last == (u32)P_BELL && lit(P_BELL, f.ms | 1u, 300) > 200 && lit(P_KICK, f.ms | 1u, 300) == 0, "the page lights the piece struck, and no other");
        f.ms += 50;
        page_shot(drums808_frame, f, argc > 2 ? (std::string(argv[2]) + ".page").c_str() : 0);
        for (unsigned k = 0; k < 24; ++k) { p.strike(1, k, HARD, s); p.render(1, out, 2); }   // more than the record holds
        const int worst = page_worst(drums808_frame, f, 200);
        check(worst > 20 && worst <= PAGE_CALLS_MOST, "a picture takes few enough paint calls");
        printf("page: at most %d paint calls a picture\n", worst);
    }

    // 7. A beat: two bars at 120 BPM, 16th notes, eight voices, written to the WAV file given.
    if (argc > 1) {
        const long STEP_FRAMES = RATE * 60 / 120 / 4;           // a 16th
        const int STEPS = 32;
        const long total = STEP_FRAMES * STEPS + RATE;           // and a second to ring out
        static short wav[2 * (88200 * 6)];
        static int mix[2 * (88200 * 6)];
        memset(mix, 0, sizeof mix);
        // keys on each 16th: kick 1, snare 4, clap 8, closed hat 19, open hat 21, cowbell 18, conga 16/17, rim 7, toms
        const char* rows[][2] = {
            {"1", "x...x.....x.x..." "x...x.....x...x."},
            {"4", "....x.......x..." "....x.......x..x"},
            {"8", "............x..." "............x..."},
            {"19","xx.xx.x.xx.x..x." "xx.xx.x.xx.x...."},
            {"21","......x.......x." "......x........."},
            {"18","..x.....x......." "..x.....x.x....."},
            {"16","...x......x....." "...x......x....."},
            {"17",".......x.......x" ".......x........"},
            {"7", "..............x." "......x........."},
            {"12","................" "..........x.x..."},
            {"14","................" "........x.x....."},
            {"22","x..............." "................"},
        };
        static Player p; p = Player();
        int out[256];
        long at = 0;
        int next_voice = 0;
        while (at < total) {
            int step = (int)(at / STEP_FRAMES);
            if (at % STEP_FRAMES < 128 && step < STEPS) {
                for (unsigned r = 0; r < sizeof rows / sizeof rows[0]; ++r) {
                    if (rows[r][1][step] != 'x') continue;
                    int v = -1;
                    for (int i = 0; i < 8 && v < 0; ++i) if (!p.sounding[(next_voice + i) & 7]) v = (next_voice + i) & 7;
                    if (v < 0) { v = next_voice; p.pending[v] |= OP1F_VOICE_CUT; }
                    next_voice = (v + 1) & 7;
                    int vel = (step % 4 == 0) ? HARD : 0x50000000;     // accents on the beat
                    p.strike(v, (unsigned)atoi(rows[r][0]), vel);
                }
            }
            for (int v = 0; v < 8; ++v) {
                if (!p.sounding[v] && !p.pending[v]) continue;
                p.render(v, out);
                for (int i = 0; i < 256 && at * 2 + i < 2 * total; ++i) mix[at * 2 + i] += out[i] >> 16;
            }
            at += 128;
        }
        for (long i = 0; i < 2 * total; ++i) {
            int y = (mix[i] * 3) >> 2;
            wav[i] = (short)(y > 32767 ? 32767 : y < -32767 ? -32767 : y);
        }
        write_wav(argv[1], wav, total);
        printf("wrote %s: %.2f s, 88,200 Hz stereo\n", argv[1], (double)total / RATE);
    }

    printf("%d of %d checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
