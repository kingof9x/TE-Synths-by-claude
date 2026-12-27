// Host test for drums909: compiles the engine's own source for the PC (32-bit, OP1F_HOST) and plays it the way the
// base would: one render a block per sounding voice, 128 frames at 88,200 a second. It checks every key at a soft
// and a hard velocity, the kick's falling pitch, the hat choke, cuts, pan and accent, and writes a demo beat.
//
//   host_test.exe [demo.wav]
//
// A pass here says the arithmetic does what it should on a PC. It says nothing about the OP-1 Field itself.

#define OP1F_HOST 1
#include "../src/drums909.cpp"
#include "host/page.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "host/more.h"

enum { K_KICK = 0, K_LONG = 1, K_SNARE = 2, K_CLAP = 5, K_CLOSED = 7, K_OPEN = 9, K_CRASH = 11, K_SOFT = 12, K_HARD = 18 };

// What the base would provide to the frame function: stubs.
extern "C" const Op1fCard op1f_card_clawd_909_drums = {};
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const int FULL = 0x7fffffff;
static const double SECOND_BLOCKS = 88200.0 / 128.0;

struct Player {
    unsigned char mem[8][VOICE_BYTES];
    int values[8];
    int more[64];               // the panel's: the preset, the kit's tune, decay and tone by key, snap by kind
    int out[256];
    Player() { memset(mem, 0, sizeof mem); defaults(); }
    void defaults() {
        values[0] = 0;              // pitch: 0 semitones
        values[1] = 0x31000000;     // start and end: a slice's, which must not matter
        values[2] = 0x33000000;
        values[3] = 1 << 29;        // play mode: one shot
        values[4] = 0;              // direction
        values[5] = 0x40000000;     // pan: centre
        values[6] = 0;              // fade: none, which must not matter
        values[7] = 0x40000000;     // gain: middle
        for (int i = 0; i < 64; ++i) more[i] = i == panel::PRESET ? 1 : i == panel::TUNE ? 0 : 50;
    }
    unsigned block(unsigned slot, unsigned voice, unsigned key, int velocity, unsigned events, unsigned step = 1u << 27) {
        Op1fDrumVoiceBlockMore whole;
        memset(&whole, 0, sizeof whole);
        Op1fDrumVoiceBlock& b = whole.block;
        whole.more = more; whole.more_count = panel::SNAP + GROUPS;
        b.bytes = sizeof whole; b.slot = slot; b.voice = voice; b.frames = 128; b.rate = 88200;
        b.out = out; b.values = values; b.step = step; b.velocity = velocity; b.events = events;
        b.state = mem[voice]; b.key = key;
        for (int i = 0; i < 256; ++i) out[i] = 0x5a5a5a5a;    // render must write every word
        return drums909_render(&whole.block);
    }
};

struct Result { int blocks; double peak; int clipped; int unwritten; bool ended; double hf_ratio; };

// Plays one key to its end (or 10 s), collecting the left channel into `mono` when given.
static Result play(unsigned key, int velocity, double* mono = 0, int mono_frames = 0, Player* use = 0) {
    Player own;
    Player& p = use ? *use : own;
    Result r = {0, 0, 0, 0, false, 0};
    double e_all = 0, e_hf = 0, last = 0;
    unsigned events = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
    for (int b = 0; b < (int)(10 * SECOND_BLOCKS); ++b) {
        unsigned alive = p.block(0, 0, key, velocity, events);
        events = 0;
        for (int i = 0; i < 256; ++i) {
            if (p.out[i] == 0x5a5a5a5a) r.unwritten++;
            double x = p.out[i] / 2147483648.0;
            if (fabs(x) > r.peak) r.peak = fabs(x);
            if (p.out[i] >= 0x7fff0000 || p.out[i] <= -0x7fff0000) r.clipped++;
            if ((i & 1) == 0) {
                int frame = b * 128 + i / 2;
                if (mono && frame < mono_frames) mono[frame] = x;
                e_all += x * x; e_hf += (x - last) * (x - last); last = x;
            }
        }
        r.blocks = b + 1;
        if (!alive) { r.ended = true; break; }
    }
    r.hf_ratio = e_all > 0 ? e_hf / e_all : 0;
    return r;
}

// The average frequency over [from, to) seconds by counting rising zero crossings.
static double frequency(const double* x, double from, double to) {
    int a = (int)(from * 88200), b = (int)(to * 88200), n = 0, first = -1, lastc = -1;
    for (int i = a + 1; i < b; ++i)
        if (x[i - 1] < 0 && x[i] >= 0) { if (first < 0) first = i; lastc = i; ++n; }
    if (n < 2) return 0;
    return (n - 1) * 88200.0 / (lastc - first);
}

static void test_every_key() {
    printf("every key, soft (velocity 32) and hard (127), all settings in the middle:\n");
    printf("  key name           soft peak  hard peak  length(s)  ends\n");
    for (unsigned key = 0; key < KEYS; ++key) {
        Result soft = play(key, 32 << 24), hard = play(key, 127 << 24);
        double secs = hard.blocks / SECOND_BLOCKS;
        printf("  %2u  %-13s  %8.3f  %8.3f  %8.2f   %s\n", key, KIT[key].name, soft.peak, hard.peak, secs,
               soft.ended && hard.ended ? "yes" : "NO");
        CHECK(soft.peak > 0.01 && hard.peak > 0.02, "key %u is (nearly) silent: %.4f / %.4f", key, soft.peak, hard.peak);
        CHECK(soft.clipped == 0 && hard.clipped == 0, "key %u clips: %d / %d samples at full scale", key, soft.clipped, hard.clipped);
        CHECK(hard.peak < 0.9, "key %u peaks at %.3f of full scale, too close to clipping", key, hard.peak);
        CHECK(soft.unwritten == 0 && hard.unwritten == 0, "key %u leaves output words unwritten", key);
        CHECK(soft.ended && hard.ended, "key %u never ends within 10 s", key);
        CHECK(secs < 6.0, "key %u takes %.2f s to end", key, secs);
        CHECK(hard.peak > soft.peak * 1.3, "key %u: hard notes are not louder (%.3f vs %.3f)", key, hard.peak, soft.peak);
    }
}

static void test_accent_brightness() {
    printf("accent: harder snare, hat and clap are brighter (more high end relative to their level):\n");
    unsigned keys[3] = {K_SNARE, K_CLOSED, K_CLAP};
    for (int i = 0; i < 3; ++i) {
        Result soft = play(keys[i], 32 << 24), hard = play(keys[i], 127 << 24);
        printf("  %-12s high-end ratio soft %.3f  hard %.3f\n", KIT[keys[i]].name, soft.hf_ratio, hard.hf_ratio);
        CHECK(hard.hf_ratio > soft.hf_ratio, "%s is not brighter when struck harder", KIT[keys[i]].name);
    }
}

static void test_kick_pitch_falls() {
    printf("kick: pitch falls from about 200 Hz toward about 50 Hz:\n");
    static double x[88200];
    unsigned kicks[4] = {K_KICK, K_LONG, K_HARD, K_KICK};
    for (int i = 0; i < 4; ++i) {
        memset(x, 0, sizeof x);
        Player noclick;
        noclick.more[panel::SNAP + G_KICK] = 0;                   // snap at zero: no click, the sine alone
        play(kicks[i], 127 << 24, x, 88200, &noclick);
        double early = frequency(x, 0.000, 0.012), late = frequency(x, 0.120, 0.300);
        printf("  %-11s first 12 ms ~%5.0f Hz, 120-300 ms ~%4.0f Hz\n", KIT[kicks[i]].name, early, late);
        CHECK(early > 1.8 * late, "%s: pitch does not fall (%.0f -> %.0f Hz)", KIT[kicks[i]].name, early, late);
        CHECK(early > 110 && early < 320, "%s: start pitch %.0f Hz is far from ~200 Hz", KIT[kicks[i]].name, early);
        CHECK(late > 35 && late < 75, "%s: settled pitch %.0f Hz is far from ~50 Hz", KIT[kicks[i]].name, late);
    }
}

static int open_hat_life(bool strike_closed, unsigned closed_slot) {
    Player p;
    unsigned events = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
    unsigned events_c = OP1F_VOICE_FRESH;
    for (int b = 0; b < (int)(10 * SECOND_BLOCKS); ++b) {
        unsigned alive = p.block(0, 0, K_OPEN, 100 << 24, events);   // open hat, slot 0, voice 0
        events = 0;
        if (strike_closed && b >= 20) {                           // closed hat from block 20, voice 1
            p.block(closed_slot, 1, K_CLOSED, 100 << 24, b == 20 ? (events_c | OP1F_VOICE_BEGINS) : 0);
        }
        if (!alive) return b + 1;
    }
    return -1;
}

static void test_choke() {
    printf("choke: a closed hat cuts an open hat on the same drum sound:\n");
    int alone = open_hat_life(false, 0), choked = open_hat_life(true, 0), other = open_hat_life(true, 1);
    printf("  open hat alone ends after %d blocks; closed hat at block 20 -> ends after %d; closed hat on another sound -> %d\n",
           alone, choked, other);
    CHECK(choked > 20 && choked <= 26, "open hat not cut within 6 blocks of the closed hat (%d)", choked);
    CHECK(alone > 100, "open hat alone is too short (%d blocks)", alone);
    CHECK(other == alone, "a closed hat on another drum sound cut this one (%d vs %d)", other, alone);
}

static void test_cut_event() {
    printf("cut: OP1F_VOICE_CUT ends a long crash within a few blocks:\n");
    Player p;
    int ended = -1;
    for (int b = 0; b < 400; ++b) {
        unsigned ev = b == 0 ? (OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS) : b == 30 ? OP1F_VOICE_CUT : 0;
        unsigned alive = p.block(0, 0, K_CRASH, 127 << 24, ev);
        if (!alive) { ended = b; break; }
    }
    printf("  cut at block 30, ended at block %d\n", ended);
    CHECK(ended >= 30 && ended <= 36, "cut voice did not end quickly (%d)", ended);
}

static void test_pan_and_gain() {
    printf("pan and gain: hard left silences the right side; zero gain is silent; a fresh voice without a note is silent:\n");
    Player p;
    p.values[5] = 0;                                              // pan hard left
    p.block(0, 0, 4, 127 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS);
    int left = 0, right = 0;
    for (int b = 0; b < 20; ++b) {
        for (int i = 0; i < 256; i += 2) { left |= p.out[i] != 0; right |= p.out[i + 1] != 0; }
        p.block(0, 0, 4, 127 << 24, 0);
    }
    CHECK(left && !right, "pan hard left: left %d right %d", left, right);
    Player g;
    g.values[7] = 0;
    unsigned alive = g.block(0, 0, 0, 127 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS);
    int any = 0;
    for (int i = 0; i < 256; ++i) any |= g.out[i];
    CHECK(alive && !any, "zero gain should be silent but still sounding");
    Player f;
    alive = f.block(0, 0, 0, 127 << 24, OP1F_VOICE_FRESH);
    any = 0;
    for (int i = 0; i < 256; ++i) any |= f.out[i];
    CHECK(!alive && !any, "a voice handed over without a note must be silent and free");
    // Full gain (twice the middle) must give the middle's output doubled and clamped at full scale, never wrapped.
    int wrong = 0;
    for (unsigned key = 0; key < KEYS; ++key) {
        Player a, m;
        m.values[7] = FULL;
        unsigned ev = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
        for (int b = 0; b < 50; ++b) {
            a.block(0, 0, key, 127 << 24, ev);
            m.block(0, 0, key, 127 << 24, ev); ev = 0;
            for (int i = 0; i < 256; ++i) {
                long long want = (long long)(a.out[i] >> 16) * 2;
                if (want > 32767) want = 32767;
                if (want < -32767) want = -32767;
                long long got = m.out[i] >> 16;
                if (got - want > 2 || want - got > 2) wrong++;
            }
        }
    }
    CHECK(wrong == 0, "full gain is not the middle's output doubled and clamped (%d samples differ)", wrong);
}

static void test_settings_move_the_sound() {
    printf("settings: decay lengthens, tune (pitch) raises the kick:\n");
    Player shortp, longp;
    for (int i = 0; i < 24; ++i) { shortp.more[panel::DECAY + i] = 0; longp.more[panel::DECAY + i] = 100; }
    Result s = play(K_CLOSED, 127 << 24, 0, 0, &shortp), l = play(K_CLOSED, 127 << 24, 0, 0, &longp);
    printf("  closed hat: decay min %d blocks, max %d blocks\n", s.blocks, l.blocks);
    CHECK(l.blocks > 2 * s.blocks, "decay setting does not lengthen the hat");
    static double lo[88200], hi[88200];
    Player up; up.values[0] = 12 << 25;
    memset(lo, 0, sizeof lo); memset(hi, 0, sizeof hi);
    play(0, 127 << 24, lo, 88200);
    // the pitch reaches render as `step`; an octave up is 2^28
    {
        Player& q = up;
        unsigned ev = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
        for (int b = 0; b < 600; ++b) {
            unsigned alive = q.block(0, 0, 0, 127 << 24, ev, 1u << 28); ev = 0;
            for (int i = 0; i < 256; i += 2) { int fr = b * 128 + i / 2; if (fr < 88200) hi[fr] = q.out[i] / 2147483648.0; }
            if (!alive) break;
        }
    }
    double f0 = frequency(lo, 0.12, 0.3), f1 = frequency(hi, 0.12, 0.3);
    printf("  kick settled pitch: %.0f Hz, an octave up: %.0f Hz\n", f0, f1);
    CHECK(f1 > 1.8 * f0 && f1 < 2.2 * f0, "tune does not move the kick an octave");
}

// ---------------------------------------------------------------------------------------------------- demo beat

static void put16(FILE* f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE* f, unsigned v) { put16(f, v & 0xffff); put16(f, v >> 16); }

static void demo(const char* path) {
    // 2 bars at 126 BPM, sixteen steps a bar, played twice. One letter a step per lane, '.' rest, 'x' hit, 'X' accent.
    struct Lane { unsigned key; const char* steps; };
    static const Lane lanes[] = {
        {0,  "X...x...x...x...X...x...x...x.x."},  // kick
        {5,  "....x.......x.......x.......X..."},  // clap
        {4,  "....x.......x..x....x.......x..x"},  // snare snappy (with the clap)
        {7,  "x.x...x.x.x...x.x.x...x.x.x...x."},  // closed hat
        {9,  "....X.......X.......X.......X.x."},  // open hat (offbeats are spaced so closed hats cut them)
        {6,  "...........................x...."},  // tom low
        {8,  ".........................x......"},  // tom mid
        {10, ".......................x........"},  // tom high
        {3,  "..x.......x.......x.......x....."},  // rim
        {11, "X..............................."},  // crash
        {13, "........x.......x.......x.......x"}, // ride
    };
    const int lanes_n = sizeof lanes / sizeof lanes[0];
    const double bpm = 126.0;
    const int step_frames = (int)(88200.0 * 60.0 / bpm / 4.0);
    const int steps = 32, repeats = 2;
    const int total = step_frames * steps * repeats + 88200;      // a second of tail
    const int blocks = total / 128;
    short* pcm = (short*)calloc((size_t)blocks * 256, sizeof(short));
    Player p;
    p.values[7] = 0x40000000;
    unsigned key_of[8]; int busy[8]; unsigned pending[8];
    for (int v = 0; v < 8; ++v) { key_of[v] = 0; busy[v] = 0; pending[v] = OP1F_VOICE_FRESH; }
    int vel_of[8] = {0};
    for (int b = 0; b < blocks; ++b) {
        int frame = b * 128;
        // notes starting in this block (quantised to the block, as the unit starts a voice at a block)
        for (int l = 0; l < lanes_n; ++l) {
            for (int r = 0; r < repeats; ++r) for (int s = 0; s < steps; ++s) {
                int at = (r * steps + s) * step_frames;
                char c = lanes[l].steps[s];
                if (c == '.' || c == 0 || at < frame || at >= frame + 128) continue;
                int v = 0;
                for (v = 0; v < 8 && busy[v] && key_of[v] != lanes[l].key; ++v) {}
                if (v == 8) v = 0;                                // steal voice 0 when all are busy
                if (busy[v]) pending[v] |= OP1F_VOICE_CUT;
                key_of[v] = lanes[l].key; busy[v] = 1; pending[v] |= OP1F_VOICE_BEGINS;
                vel_of[v] = (c == 'X' ? 127 : 90) << 24;
            }
        }
        int mix[256] = {0};
        for (int v = 0; v < 8; ++v) {
            if (!busy[v]) continue;
            unsigned alive = p.block(0, (unsigned)v, key_of[v], vel_of[v], pending[v]);
            pending[v] = 0;
            for (int i = 0; i < 256; ++i) mix[i] += p.out[i] >> 17;     // half level: several voices sum
            if (!alive) busy[v] = 0;
        }
        for (int i = 0; i < 256; ++i) {
            int x = mix[i];
            pcm[b * 256 + i] = (short)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
        }
    }
    FILE* f = fopen(path, "wb");
    if (!f) { printf("  cannot write %s\n", path); ++failures; free(pcm); return; }
    unsigned bytes = (unsigned)blocks * 256u * 2u;
    fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, 88200); put32(f, 88200 * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, bytes);
    fwrite(pcm, 2, (size_t)blocks * 256, f);
    fclose(f);
    free(pcm);
    printf("demo beat written: %s (%.1f s, 88,200 Hz stereo)\n", path, total / 88200.0);
}

// The page: the struck key's drum and settings, what moves with it, and how much it paints.
static void test_page(const char* path) {
    static Player p;
    int canvas;
    more_start();
    Op1fFrame f = {40, 0, 1000, 0, 0, 0, 0, &op1f_card_clawd_909_drums, 0, &canvas};
    drums909_shown(OP1F_PLACE_DRUM + 5, OP1F_SHOWN_UP);
    page_shot(drums909_frame, f, 0);
    CHECK(page_says("strike a key"), "the page asks for a key before the first");
    p.block(5, 0, 0, 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS);
    p.block(5, 1, K_OPEN, 100 << 24, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS);
    f.ms += 16;
    page_shot(drums909_frame, f, 0);
    CHECK(page_says("open hat") && page_says("key 10") && page_says("snap") && page_says("50"), "the page names the hat and its settings");
    CHECK(seen.at[P_CROWD] && seen.at[P_LASERS] && !seen.at[P_WALL], "the kick moves the crowd, the hat the lasers");
    f.ms += 50;
    page_shot(drums909_frame, f, path ? (std::string(path) + ".page").c_str() : 0);
    // The knobs: decay, tone and snap of the last struck key, presets and the kit's tune with shift.
    const int* m = more_values[5];
    CHECK(more_turn(drums909_input, 0, 3, false) == 0, "blue alone must stay the drum sampler's own pitch");
    CHECK(more_turn(drums909_input, 1, 5, false) && more_turn(drums909_input, 2, -4, false) && more_turn(drums909_input, 3, 100, false), "the panel does not take its turns");
    f.ms += 16; page_shot(drums909_frame, f, 0);
    CHECK(m[panel::DECAY + K_OPEN] == 60 && m[panel::TONE + K_OPEN] == 42 && m[panel::SNAP + G_HAT] == 100 && m[panel::DECAY] == 50, "the knobs do not set the hat's own values");
    for (int n = 2; n <= 5; ++n) {
        more_turn(drums909_input, 0, 1, true);
        f.ms += 16; f.shift = 1; page_shot(drums909_frame, f, 0);
        CHECK(m[panel::PRESET] == n && m[panel::TUNE] == PRESETS[n - 1].tune && m[panel::DECAY + K_OPEN] == PRESETS[n - 1].decay[G_HAT] && page_says(PRESETS[n - 1].name), "preset %d does not load", n);
    }
    more_turn(drums909_input, 0, -9, true); more_turn(drums909_input, 1, 50, true);
    f.ms += 16; page_shot(drums909_frame, f, 0);
    f.shift = 0;
    CHECK(m[panel::PRESET] == 1 && m[panel::TUNE] == 12 && m[panel::DECAY + K_OPEN] == 50 && !more_refused, "classic and the kit's tune do not come back");
    more_start();
    for (unsigned k = 0; k < 24; ++k) p.block(5, 2, k, 100 << 24, OP1F_VOICE_BEGINS);     // more than the record holds
    const int worst = page_worst(drums909_frame, f, 200);
    CHECK(worst > 20 && worst <= PAGE_CALLS_MOST, "a picture takes %d paint calls", worst);
    printf("page: at most %d paint calls a picture\n", worst);
}

int main(int argc, char** argv) {
    test_every_key();
    test_accent_brightness();
    test_kick_pitch_falls();
    test_choke();
    test_cut_event();
    test_pan_and_gain();
    test_settings_move_the_sound();
    if (argc > 1) demo(argv[1]);
    test_page(argc > 2 ? argv[2] : 0);
    printf("\n%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
