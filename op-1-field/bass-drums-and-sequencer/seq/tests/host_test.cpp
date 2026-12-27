// Host-side test of the acid sequencer. It compiles acid_seq.cpp for a computer (OP1F_HOST, as
// open-field's own host tests do), stands in for the base's helpers, and drives the pack's callbacks the
// way the base would: frames, knob turns and presses, keys, and clock ticks at 96 pulses a quarter note.
//
// It checks the generator (the same seeds give the same pattern, density only adds notes, locks keep
// parts, values stay in range), the player (no note begun twice, every note ended, accents at velocity
// 100 and over, slides as overlapping notes, loop length, direction, swing, auto generation) and the pack
// (hold and latch play modes, the knobs and pages, acid.bin written and read back, the page painted).
//
// It writes MIDI files of generated lines into tests/out/ so they can be played through any synth.
// It proves nothing about the OP-1 Field itself.
//
//   g++ -m32 -std=c++11 -O2 -DOP1F_HOST -I <open-field>/module -I ../common -o host_test tests/host_test.cpp && ./host_test <out dir>
// A second name is where a picture of the page goes; a third is a folder for a film of the page, a .page file a frame.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <set>

#include "../acid_seq.cpp"
#include "host/page.h"

// ------------------------------------------------------------------ what the base would offer

extern "C" const Op1fCard op1f_card_clawd_acid_seq = {};

struct Event { unsigned at; bool on; unsigned note, velocity; };
static std::vector<Event> events;
static unsigned clock_now;
static std::set<unsigned> sounding;
static int doubled, unmatched;
static std::map<std::string, std::vector<unsigned char> > disk;
static int masked;

extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" unsigned op1f_mask() { ++masked; return 7; }
extern "C" void op1f_unmask(unsigned) { --masked; }
extern "C" int op1f_note_on(const Op1fCard*, unsigned note, unsigned velocity, unsigned) {
    if (masked) ++unmatched;                                // a helper inside a masked section: not allowed
    if (sounding.count(note)) { ++doubled; return 0; }      // the base refuses a note already sounding
    sounding.insert(note);
    events.push_back(Event{ clock_now, true, note, velocity });
    return 1;
}
extern "C" int op1f_note_off(const Op1fCard*, unsigned note, unsigned) {
    if (masked) ++unmatched;
    if (!sounding.count(note)) return 0;
    sounding.erase(note);
    events.push_back(Event{ clock_now, false, note, 0 });
    return 1;
}
extern "C" int op1f_read(const Op1fCard*, unsigned, const char* name, void* buffer, unsigned room) {
    if (!disk.count(name)) return -1;
    const std::vector<unsigned char>& f = disk[name];
    if (f.size() > room) return -2;
    std::memcpy(buffer, f.data(), f.size());
    return (int)f.size();
}
static int writes_tried, write_fails;                      // write_fails > 0: the next writes answer an error
extern "C" int op1f_write(const Op1fCard*, unsigned, const char* name, const void* data, unsigned bytes) {
    ++writes_tried;
    if (write_fails > 0) { --write_fails; return -5; }
    const unsigned char* p = (const unsigned char*)data;
    disk[name] = std::vector<unsigned char>(p, p + bytes);
    return (int)bytes;
}

// ------------------------------------------------------------------ checks

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

// ------------------------------------------------------------------ MIDI files

static void put32(std::vector<unsigned char>& v, unsigned x) { for (int s = 24; s >= 0; s -= 8) v.push_back((unsigned char)(x >> s)); }
static void put_var(std::vector<unsigned char>& v, unsigned x) {
    unsigned char b[5]; int n = 0;
    do { b[n++] = x & 0x7f; x >>= 7; } while (x);
    while (n > 1) v.push_back(b[--n] | 0x80);
    v.push_back(b[0]);
}

// One track at 96 ticks a quarter note (the clock's own pulses), at `bpm`.
static void write_midi(const std::string& path, const std::vector<Event>& ev, unsigned bpm, const char* name) {
    std::vector<unsigned char> t;
    put_var(t, 0); t.push_back(0xff); t.push_back(0x03); t.push_back((unsigned char)std::strlen(name));
    for (const char* c = name; *c; ++c) t.push_back((unsigned char)*c);
    unsigned us = 60000000u / bpm;
    put_var(t, 0); t.push_back(0xff); t.push_back(0x51); t.push_back(3);
    t.push_back((unsigned char)(us >> 16)); t.push_back((unsigned char)(us >> 8)); t.push_back((unsigned char)us);
    unsigned last = ev.empty() ? 0 : ev[0].at;
    for (const Event& e : ev) {
        put_var(t, e.at - last); last = e.at;
        t.push_back(e.on ? 0x90 : 0x80); t.push_back((unsigned char)e.note); t.push_back((unsigned char)(e.on ? e.velocity : 64));
    }
    put_var(t, 0); t.push_back(0xff); t.push_back(0x2f); t.push_back(0);
    std::vector<unsigned char> f;
    const char head[] = "MThd"; f.insert(f.end(), head, head + 4); put32(f, 6);
    f.push_back(0); f.push_back(0); f.push_back(0); f.push_back(1); f.push_back(0); f.push_back(96);
    const char track[] = "MTrk"; f.insert(f.end(), track, track + 4); put32(f, (unsigned)t.size());
    f.insert(f.end(), t.begin(), t.end());
    FILE* out = std::fopen(path.c_str(), "wb");
    if (out) { std::fwrite(f.data(), 1, f.size(), out); std::fclose(out); }
}

// ------------------------------------------------------------------ the core alone

static const u32 GOLDEN = 0xee18b131u;                           // types 1 to 16, 24 seeds, four densities

static bool same(const Pattern& a, const Pattern& b) {
    if (a.length != b.length) return false;
    for (int i = 0; i < STEPS; ++i)
        if (a.step[i].degree != b.step[i].degree || a.step[i].octave != b.step[i].octave
            || a.step[i].accent != b.step[i].accent || a.step[i].gate != b.step[i].gate) return false;
    return true;
}

static void firsts(i32* p) { for (int i = 0; i < PARAMS; ++i) p[i] = LIMITS[i].first; }

struct Capture {
    std::vector<Event> ev;
    std::set<unsigned> on;
    int doubled = 0;
    unsigned now = 0;
};
static bool cap_on(void* u, u32 note, u32 vel) {
    Capture* c = (Capture*)u;
    if (c->on.count(note)) { ++c->doubled; return false; }
    c->on.insert(note); c->ev.push_back(Event{ c->now, true, note, vel }); return true;
}
static void cap_off(void* u, u32 note) {
    Capture* c = (Capture*)u;
    if (!c->on.count(note)) return;
    c->on.erase(note); c->ev.push_back(Event{ c->now, false, note, 0 });
}

// Plays `pulses` pulses of a pattern through the core's player, then stops it.
static Capture run_core(const Pattern& pat, const i32* params, i32 root, unsigned pulses, unsigned* asks = 0) {
    Capture c;
    Out out = { &c, cap_on, cap_off };
    Player pl; reset(pl);
    start(pl, 0, 0);
    for (c.now = 0; c.now < pulses; ++c.now) {
        u32 w = tick(pl, &pat, 0, params, root, c.now, out);
        if (asks && (w & WANT_GENERATE)) asks[(*asks < 15 ? ++*asks : 15)] = c.now;
    }
    stop(pl, out);
    return c;
}

static std::vector<unsigned> onsets(const Capture& c) {
    std::vector<unsigned> v;
    for (const Event& e : c.ev) if (e.on) v.push_back(e.at);
    return v;
}

static void test_core() {
    std::printf("-- the generator\n");
    i32 p[PARAMS]; firsts(p);
    Seeds s; first_seeds(s, 0);
    Pattern a, b; build(a, s, p); build(b, s, p);
    check(same(a, b), "the same seeds and values give the same pattern");
    Seeds t = s; reseed(t, 15u, 12345u);
    build(b, t, p);
    check(!same(a, b), "new seeds give a different pattern");

    bool superset = true, first_on = true, counts_grow = true;
    int last_count = 0;
    for (int type = 10; type <= 64; type += 9) for (int d = 0; d <= 100; ++d) {
        p[TYPE] = type;
        if (d == 0) last_count = 0;
        p[DENSITY] = d; Pattern x; build(x, s, p);
        if (d > 0) {
            p[DENSITY] = d - 1; Pattern y; build(y, s, p);
            for (int i = 0; i < STEPS; ++i) if (y.step[i].gate != GATE_REST && x.step[i].gate == GATE_REST) superset = false;
        }
        if (x.step[0].gate == GATE_REST) first_on = false;
        int n = 0; for (int i = 0; i < STEPS; ++i) n += x.step[i].gate != GATE_REST;
        if (n < last_count) counts_grow = false;
        last_count = n;
        if ((d == 100 && n != STEPS) || (d == 0 && n != 1)) counts_grow = false;
    }
    check(superset, "turning density up only adds notes, it never moves the others");
    check(first_on, "the first step always plays");
    check(counts_grow, "density 0 % plays the first step alone, 100 % all 64, and it never falls between");
    firsts(p);

    bool ranges = true;
    for (int r = 0; r <= 4; ++r) for (int type = 1; type <= TYPES; ++type) for (u32 seed = 0; seed < 40; ++seed) {
        p[RANGE] = r; p[TYPE] = type; Seeds q; first_seeds(q, seed); Pattern x; build(x, q, p);
        for (int i = 0; i < STEPS; ++i) {
            if (x.step[i].octave < RANGE_LOW[r] || x.step[i].octave > RANGE_HIGH[r]) ranges = false;
            if (x.step[i].degree < -3 || x.step[i].degree > 9) ranges = false;
            if (x.step[i].gate > GATE_SLIDE || x.step[i].accent > 1) ranges = false;
        }
    }
    check(ranges, "octaves stay in the chosen range, degrees, gates and accents in theirs (5 ranges x 64 types x 40 seeds, 64 steps each)");
    firsts(p);

    Seeds l = s; reseed(l, 15u & ~(u32)(LOCK_NOTES | LOCK_OCTAVES), 999u);
    Pattern x; build(x, l, p);
    bool kept = true, moved = false;
    for (int i = 0; i < STEPS; ++i) {
        if (x.step[i].degree != a.step[i].degree || x.step[i].octave != a.step[i].octave) kept = false;
        if (x.step[i].gate != a.step[i].gate || x.step[i].accent != a.step[i].accent) moved = true;
    }
    check(kept && moved, "with notes and octaves locked, generating keeps them and changes the rhythm");

    // Type: more acid, more of the root (counted over many seeds).
    int root1 = 0, root16 = 0;
    for (u32 seed = 0; seed < 200; ++seed) {
        Seeds q; first_seeds(q, seed); Pattern y;
        p[TYPE] = 1; build(y, q, p); for (int i = 0; i < STEPS; ++i) root1 += y.step[i].degree == 0;
        p[TYPE] = 16; build(y, q, p); for (int i = 0; i < STEPS; ++i) root16 += y.step[i].degree == 0;
    }
    std::printf("      root notes over 200 patterns: type 1 %d, type 16 %d\n", root1, root16);
    check(root16 > root1 * 2, "type 16 leans on the root far more than type 1");
    firsts(p);

    // Sixty-four types: no two alike, and each family does what its name says.
    {
        bool apart = true;
        for (u32 seed = 0; seed < 8; ++seed) {
            Seeds q; first_seeds(q, seed); Pattern all[TYPES];
            for (int type = 1; type <= TYPES; ++type) { p[TYPE] = type; build(all[type - 1], q, p); }
            for (int x = 0; x < TYPES; ++x) for (int y = 0; y < x; ++y) if (same(all[x], all[y])) apart = false;
        }
        check(apart, "the 64 types make 64 different patterns from the same seeds (8 seeds)");
        bool rhythm = true;
        for (int type = 17; type <= TYPES; ++type) {
            p[TYPE] = type; p[DENSITY] = 50; Seeds q; first_seeds(q, (u32)type); Pattern y; build(y, q, p);
            for (u32 i = 1; i < (u32)STEPS; ++i) if ((y.step[i].gate != GATE_REST) != on_rhythm(kind(type), i)) rhythm = false;
        }
        check(rhythm, "types 17 to 64 at 50 %: exactly the type's own rhythm, in all four bars");
        firsts(p);
        int again = 0, of = 0;
        for (u32 seed = 0; seed < 50; ++seed) for (int type = 49; type <= 56; ++type) {
            p[TYPE] = type; Seeds q; first_seeds(q, seed); Pattern y; build(y, q, p);
            for (int i = kind(type).cell; i < STEPS; ++i) { ++of; again += y.step[i].degree == y.step[i - kind(type).cell].degree; }
        }
        std::printf("      riff: %d of %d notes are the ones a cell before\n", again, of);
        check(again * 4 > of * 3, "a riff type repeats its figure");
        firsts(p);
    }

    // The first 16 types are the ones the version before had: this sum was taken from its code.
    {
        u32 sum = 0;
        for (u32 seed = 0; seed < 24; ++seed) for (int type = 1; type <= 16; ++type) for (int d = 4; d <= 16; d += 4) {
            p[TYPE] = type; p[DENSITY] = (d * 25) >> 2; Seeds q; first_seeds(q, seed); Pattern y; build(y, q, p);
            for (int i = 0; i < 16; ++i)
                sum = mix(sum + (u32)(y.step[i].degree + 8) + (u32)(y.step[i].octave + 4) * 32u + y.step[i].accent * 512u + y.step[i].gate * 1024u);
        }
        std::printf("      sum of types 1 to 16: 0x%08x\n", sum);
        check(sum == GOLDEN, "types 1 to 16 make the same patterns as before");
        firsts(p);
    }

    // Velocity and the semitone sums.
    check(velocity(true, 0) == 99 && velocity(false, 0) == 99, "accent 0: every note at 99 (acid rain hears no accent)");
    check(velocity(true, 100) == 127 && velocity(false, 100) == 44, "accent 100: accented 127, others 44");
    check(velocity(true, 1) >= 100 && velocity(false, 1) < 100, "any accent above 0: accented notes at 100 or over, others under");
    check(semitones(0, 0) == 0 && semitones(7, 0) == 12 && semitones(-1, 0) == -2 && semitones(5, 4) == 12,
          "scale degrees wrap into octaves (minor: 7 is +12, -1 is -2; minor pentatonic: 5 is +12)");
    bool hundredths = true;
    for (int v = 0; v <= 43698; ++v) if (hundredth(v) != v / 100) hundredths = false;
    check(hundredths, "x/100 without division is exact for 0 to 43,698");
}

static void test_player() {
    std::printf("-- the player\n");
    i32 p[PARAMS]; firsts(p);
    Seeds s; first_seeds(s, 3);
    Pattern pat; build(pat, s, p);

    // Every pattern of many seeds and types: no note begun twice, every note ended, the 16ths on the grid.
    int doubled = 0, open = 0, off_grid = 0, bad_vel = 0, slides = 0, ties = 0;
    for (u32 seed = 0; seed < 64; ++seed) for (int type = 1; type <= 16; type += 5) for (int gate = 1; gate <= 200; gate += 66) {
        firsts(p); p[TYPE] = type; p[GATE] = gate;
        Seeds q; first_seeds(q, seed); Pattern x; build(x, q, p);
        Capture c = run_core(x, p, 36, 96 * 16);
        doubled += c.doubled;
        open += (int)c.on.size();
        std::set<unsigned> held;
        for (const Event& e : c.ev) {
            if (e.on) {
                if (e.at % 24) ++off_grid;
                if (!held.empty()) ++slides;
                held.insert(e.note);
                if (e.velocity < 1 || e.velocity > 127 || e.note > 127) ++bad_vel;
            } else held.erase(e.note);
        }
        for (int i = 0; i < STEPS; ++i)
            if (x.step[i].gate == GATE_SLIDE && x.step[(i + 1) & 15].gate != GATE_REST
                && pitch(x.step[i], p, 36) == pitch(x.step[(i + 1) & 15], p, 36)) ++ties;
    }
    std::printf("      over 64 seeds x 4 types x 4 gates, 4 bars each: %d slide (overlapping) note-ons, %d ties in the patterns\n", slides, ties);
    check(doubled == 0, "no note is begun while it already sounds");
    check(open == 0, "every note is ended by the stop");
    check(off_grid == 0, "without swing every note begins on a 16th");
    check(bad_vel == 0, "notes and velocities within 0-127 / 1-127");
    check(slides > 0, "slides happen: a note begins while the one before still sounds");

    // Accents: velocity 100 and over exactly on accented steps.
    firsts(p); p[DENSITY] = 100; p[GATE] = 50; build(pat, s, p);
    Capture c = run_core(pat, p, 36, 96 * 4);
    bool accents = true; int k = 0;
    for (const Event& e : c.ev) if (e.on) { if ((e.velocity >= 100) != (pat.step[k].accent != 0)) accents = false; ++k; }
    check(k == 16 && accents, "density 16, one bar: 16 notes, velocity 100+ exactly on the accented steps");

    // The first note is the root at step 0 when its degree and octave are 0.
    // Loop length 4: the onsets repeat every 4 steps.
    firsts(p); p[DENSITY] = 100; p[LENGTH] = 4; p[GATE] = 50; build(pat, s, p);
    c = run_core(pat, p, 36, 96 * 4);
    bool loops = true; std::vector<unsigned> notes;
    for (const Event& e : c.ev) if (e.on) notes.push_back(e.note);
    for (size_t i = 4; i < notes.size(); ++i) if (notes[i] != notes[i - 4]) loops = false;
    check(notes.size() == 16 && loops, "steps 4: the line repeats every four steps");

    // Changing keys. Three keys' patterns of 8, 8 and 4 steps, every step playing.
    {
        firsts(p); p[DENSITY] = 100; p[GATE] = 50; p[LENGTH] = 8;
        Pattern bank[KEYS];
        for (u32 k = 0; k < (u32)KEYS; ++k) { Seeds q; first_seeds(q, k); build(bank[k], q, p); }
        bank[2].length = 4;
        struct Went { int key, step; };
        // Plays 24 steps: key 0 for five steps, then `to` is asked.
        auto run = [&](int change, int to) {
            std::vector<Went> went;
            Capture sink2; Out out2 = { &sink2, cap_on, cap_off };
            Player q; reset(q); start(q, 0, 0);
            p[CHANGE] = change;
            for (unsigned n = 0; n < 24 * 24; ++n) {
                sink2.now = n;
                tick(q, bank, n < 24 * 5 ? 0 : to, p, 36, n, out2);
                if (n % 24 == 0) went.push_back(Went{ q.key, q.shown });
            }
            stop(q, out2);
            return went;
        };
        std::vector<Went> w = run(CHANGE_STEP, 1);
        check(w[4].key == 0 && w[4].step == 4 && w[5].key == 1 && w[5].step == 5 && w[8].key == 1 && w[8].step == 0,
              "change step: the other key's pattern joins in on the next step, at the place the first was at");
        w = run(CHANGE_RESTART, 1);
        check(w[4].key == 0 && w[5].key == 1 && w[5].step == 0 && w[6].step == 1,
              "change start: the other key's pattern begins from its first step on the next step");
        w = run(CHANGE_BAR, 1);
        check(w[5].key == 0 && w[7].key == 0 && w[7].step == 7 && w[8].key == 1 && w[8].step == 0,
              "change bar: the first key's pattern plays its round out, then the other begins from its first step");
        w = run(CHANGE_STEP, 2);
        check(w[5].key == 2 && w[5].step == 0 && w[9].step == 0,
              "change step into a shorter pattern: past its end it begins from its first step, and loops at its own length");
        p[CHANGE] = 0;
        check(root_note(ROOT_KEY, 53) == 53 && root_note(ROOT_C, 53) == 36 && root_note(12, 70) == 47,
              "root: the key held, or C2 to B2 whatever key is held");
    }

    // Directions, through the positions the player reports.
    firsts(p); p[LENGTH] = 5; build(pat, s, p);
    Player pl; reset(pl); start(pl, 0, 0);
    Capture sink; Out out = { &sink, cap_on, cap_off };
    p[DIRECTION] = DIR_PENDULUM; std::vector<int> order;
    for (unsigned n = 0; n < 24 * 10; ++n) { sink.now = n; if (n % 24 == 0) { tick(pl, &pat, 0, p, 36, n, out); order.push_back(pl.shown); } else tick(pl, &pat, 0, p, 36, n, out); }
    int want_pend[10] = { 0, 1, 2, 3, 4, 3, 2, 1, 0, 1 };
    bool pend = true; for (int i = 0; i < 10; ++i) if (order[i] != want_pend[i]) pend = false;
    check(pend, "pendulum over 5 steps: 1 2 3 4 5 4 3 2 1 2");
    stop(pl, out);
    reset(pl); start(pl, 0, 0); order.clear(); p[DIRECTION] = DIR_BACKWARD;
    for (unsigned n = 0; n < 24 * 6; ++n) { sink.now = n; tick(pl, &pat, 0, p, 36, n, out); if (n % 24 == 0) order.push_back(pl.shown); }
    int want_back[6] = { 4, 3, 2, 1, 0, 4 };
    bool back = true; for (int i = 0; i < 6; ++i) if (order[i] != want_back[i]) back = false;
    check(back, "backward over 5 steps: 5 4 3 2 1 5");
    stop(pl, out);

    // Swing: 50 straight, 0 every second 16th 12 pulses late, 100 the same early.
    static const struct { int swing, late; const char* what; } SWUNG[] = {
        { 50, 0, "swing 50: straight" }, { 0, 12, "swing 0: every second 16th 12 pulses (a 32nd) late" },
        { 100, -12, "swing 100: every second 16th 12 pulses early" }, { 25, 6, "swing 25: 6 pulses late" }, { 75, -6, "swing 75: 6 pulses early" } };
    for (const auto& w : SWUNG) {
        firsts(p); p[DENSITY] = 100; p[SWING] = w.swing; p[GATE] = 30; build(pat, s, p);
        std::vector<unsigned> on = onsets(run_core(pat, p, 36, 96 * 2));
        bool swung = on.size() >= 8;
        for (size_t i = 0; swung && i < 8; ++i) if ((int)on[i] != (int)i * 24 + ((i & 1) ? w.late : 0)) swung = false;
        check(swung, w.what);
    }
    {
        // Turned while it plays, it never drifts off the unit's 16ths; from a second 16th, that note is the one moved.
        firsts(p); p[DENSITY] = 100; p[GATE] = 30; build(pat, s, p);
        Capture w; Out to = { &w, cap_on, cap_off };
        Player q; reset(q); start(q, 0, 0);
        for (w.now = 0; w.now < 96 * 8; ++w.now) { p[SWING] = w.now < 96 * 7 ? (int)((w.now * 37u) % 101u) : 50; tick(q, &pat, 0, p, 36, w.now, to); }
        stop(q, to);
        bool level = true; int last = 0;
        for (unsigned at : onsets(w)) if (at >= 96 * 7) { ++last; if (at % 24) level = false; }
        check(level && last == 4, "swing turned about for seven beats, then back to 50: on the 16ths again, no drift");
        p[SWING] = 0; Capture v; Out tv = { &v, cap_on, cap_off };
        reset(q); start(q, 100, 20);                      // the next 16th is the pair's second, at 104
        for (v.now = 100; v.now < 200; ++v.now) tick(q, &pat, 0, p, 36, v.now, tv);
        stop(q, tv);
        std::vector<unsigned> on = onsets(v);
        check(on.size() >= 3 && on[0] == 104 + 12 && on[1] == 128 && on[2] == 152 + 12, "a line begun on a second 16th swings with the unit's beat, not against it");
    }

    // Sixty-four steps: the whole of them play, then the first again.
    {
        firsts(p); p[LENGTH] = 64; p[TYPE] = 44; p[DENSITY] = 100; p[GATE] = 50; build(pat, s, p);
        Player q; reset(q); start(q, 0, 0); Capture w; Out to = { &w, cap_on, cap_off };
        bool order64 = true;
        for (w.now = 0; w.now < 24 * 130; ++w.now) { tick(q, &pat, 0, p, 36, w.now, to); if (w.now % 24 == 0 && q.shown != (int)(w.now / 24 % 64)) order64 = false; }
        stop(q, to);
        check(order64, "steps 64: 1 to 64, then 1 again");
    }

    // Start on the next 16th of the unit's clock.
    reset(pl); start(pl, 1000, 30);
    check(pl.next_at == 1000 + 18, "started at pulse 30, the first step waits 18 pulses for the next 16th");
    reset(pl);

    // Auto generation: asked 4 steps before the end of each period.
    firsts(p); p[EVERY] = 2;   // 2 bars
    unsigned asks[16] = { 0 };
    run_core(pat, p, 36, 96 * 4 * 6, asks);
    check(asks[0] == 3 && asks[1] == 27 * 24 && asks[2] == 59 * 24 && asks[3] == 91 * 24,
          "auto every 2 bars, 6 bars played: asked at steps 28, 60 and 92 (4 steps before each 2-bar line)");

    // Jitter 100: still no note begun twice, every note ended.
    firsts(p); p[JITTER] = 100; p[DENSITY] = 88; build(pat, s, p);
    c = run_core(pat, p, 36, 96 * 32);
    check(c.doubled == 0 && c.on.empty(), "jitter 100 over 32 bars: no note begun twice, every note ended");
    firsts(p); p[DIRECTION] = DIR_RANDOM; c = run_core(pat, p, 36, 96 * 32);
    check(c.doubled == 0 && c.on.empty(), "random direction over 32 bars: no note begun twice, every note ended");
}

// ------------------------------------------------------------------ the pack, through its callbacks

static Op1fFrame frame_now;
static unsigned ms_now;
static char canvas_dummy[4];

static void frame(bool page = true) {
    std::memset(&frame_now, 0, sizeof frame_now);
    frame_now.bytes = 40; frame_now.ms = ms_now; frame_now.page = page ? &op1f_card_clawd_acid_seq : 0;
    frame_now.canvas = page ? canvas_dummy : 0;
    acid_frame(&frame_now);
    ms_now += 16;
}

static void ticks(unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        Op1fTick t; std::memset(&t, 0, sizeof t);
        t.bytes = 32; t.host = 0; t.count = clock_now; t.pulse = clock_now % 48; t.tempo = 12000; t.us = 5208;
        acid_tick(&t);
        ++clock_now;
        if (clock_now % 24 == 0) frame();
    }
}

static int key(bool down, int k, unsigned note, bool shift = false) {
    Op1fKey e; std::memset(&e, 0, sizeof e);
    e.bytes = 32; e.what = down ? OP1F_DOWN : OP1F_UP; e.host = 0; e.key = k; e.note = note; e.velocity = down ? 90 : 0; e.shift = shift;
    return acid_key(&e);
}

static int input(unsigned what, unsigned k, int turn = 0, unsigned shift = 0) {
    Op1fInput e; std::memset(&e, 0, sizeof e);
    e.bytes = 40; e.what = what; e.key = k; e.turn = turn; e.mine = 1; e.shift = shift;
    return acid_input(&e);
}

static int ons() { int n = 0; for (const Event& e : events) n += e.on; return n; }

static void test_pack(const std::string& dir, const char* picture) {
    std::printf("-- the pack\n");
    frame(); frame();
    check(live.serial != 0 && state.params[TYPE] == LIMITS[TYPE].first, "the first frame makes and hands over the patterns");
    bool differ = true;
    for (int k = 1; k < KEYS; ++k) if (same(state.patterns[k], state.patterns[k - 1])) differ = false;
    check(differ, "a new unit: every one of the 24 keys holds a pattern of its own");
    ticks(96);
    check(events.empty() && live.fresh == 0, "hold mode: nothing plays before a key; tick has taken every key's pattern");
    check(key(true, 7, 48) == 1, "a key is taken");
    ticks(96 * 2);
    int a = ons();
    check(a > 0 && playing_key == 7 && state.chosen == 7, "hold mode: holding a key plays that key's pattern, and the knobs are on it");
    check(events[0].note == (unsigned)pitch(state.patterns[7].step[0], state.params, 36),
          "the first note is the first step of the key's pattern, from the fixed root C2 whatever the key");
    key(true, 9, 51);                                      // a second key: its pattern takes over
    ticks(96);
    check(playing_key == 9 && state.chosen == 9, "a second key: the line changes to that key's pattern");
    key(false, 9, 51);
    ticks(48);
    int b = ons();
    check(b > a && playing_key == 7 && state.chosen == 7, "the second key let go with the first still down: the first key's pattern is back");
    key(true, 9, 51); ticks(24);
    key(false, 7, 48);
    ticks(48);
    check(playing_key == 9, "the first key let go with the second down: the second goes on");
    b = ons();
    key(false, 9, 51);
    ticks(96);
    check(ons() == b && sounding.empty() && playing_key == -1, "every key let go: it stops and nothing sounds");
    check(doubled == 0 && unmatched == 0, "no note begun twice; no base helper called inside a masked section");

    // Shift and a key in hold mode: chosen for the knobs, not played.
    key(true, 4, 45, true); ticks(48);
    check(ons() == b && state.chosen == 4, "hold mode: shift and a key chooses it for the knobs and plays nothing");
    key(false, 4, 45); ticks(24);
    check(state.chosen == 4, "and it stays chosen when let go");

    // The chosen key's own values: steps turned on key 4 leave key 7 alone.
    input(OP1F_TURN, KNOB_THIRD, -8 * 1024); frame();
    check(state.bank[4].length == 8 && state.patterns[4].length == 8 && state.bank[7].length == 16,
          "page 1's third knob sets the chosen key's steps and no other key's");
    key(true, 7, 48, true); key(false, 7, 48); frame();
    check(state.params[LENGTH] == 16, "choosing another key puts its own values on the knobs");
    key(true, 4, 45, true); key(false, 4, 45); frame();
    check(state.params[LENGTH] == 8, "and back: the first key's values again");

    // Root "key": the held key's note is the root, as before.
    input(OP1F_DOWN, PRESS0 + KNOB_SECOND); frame();
    input(OP1F_DOWN, PRESS0 + KNOB_SECOND); frame();
    check(state.page == 2, "two presses of the second knob: page 3 (play)");
    input(OP1F_TURN, KNOB_BLUE, -1024); frame();
    check(state.params[ROOT] == ROOT_KEY, "page 3's blue knob turned down: root follows the key");
    size_t mark = events.size();
    key(true, 7, 48); ticks(48); key(false, 7, 48); ticks(24);
    check(events.size() > mark && events[mark].note == (unsigned)pitch(state.patterns[7].step[0], state.params, 48),
          "root key: the line plays from the held key's own note");
    input(OP1F_TURN, KNOB_BLUE, 1024); frame();
    b = ons();

    // The knobs: the fourth page's red knob sets latch.
    input(OP1F_DOWN, PRESS0 + KNOB_SECOND); frame();
    check(state.page == 3, "a third press: page 4 (keys)");
    input(OP1F_TURN, KNOB_RED, 1024); frame();
    check(state.params[MODE] == MODE_LATCH && mode_now == MODE_LATCH, "the red knob on page 4 turns latch on");
    input(OP1F_DOWN_SHIFT, PRESS0 + KNOB_SECOND); frame();
    check(state.page == 2, "shift and the second knob's press: the page before");
    input(OP1F_DOWN, PRESS0 + KNOB_SECOND); frame();
    key(true, 3, 45); key(false, 3, 45);
    ticks(96 * 2);
    int c = ons();
    check(c > b && playing_key == 3, "latch mode: a key tapped starts its pattern, and it keeps playing after the key is let go");
    key(true, 11, 53); key(false, 11, 53); ticks(48);
    check(playing_key == 11, "latch mode: another key tapped changes to its pattern");
    // Change "bar": the next key waits for the loop's end.
    input(OP1F_TURN, KNOB_BLUE, 1024); frame();
    check(state.params[CHANGE] == CHANGE_BAR, "page 4's blue knob: change at the loop's end");
    while (playing_step != 2) ticks(1);
    key(true, 13, 55); key(false, 13, 55); ticks(24 * 4);
    check(playing_key == 11 && state.chosen == 13, "change bar: the key playing goes on while the new one waits, already on the knobs");
    while (playing_key == 11) ticks(1);
    check(playing_key == 13 && playing_step == 0, "at the loop's end the new key's pattern begins from its first step");
    input(OP1F_TURN, KNOB_BLUE, -1024); frame();
    key(true, 3, 45, true); key(false, 3, 45);
    ticks(48);
    int d = ons();
    ticks(96);
    check(ons() == d && sounding.empty(), "latch mode: shift and a key stops it");

    // Generate: a new pattern into the chosen key only; with everything locked, the same one.
    Pattern before, other; before = state.patterns[3]; other = state.patterns[5];
    input(OP1F_DOWN, PRESS0 + KNOB_RED); frame();
    check(state.chosen == 3 && !same(before, state.patterns[3]) && same(other, state.patterns[5]),
          "the red knob's press generates a new pattern into the chosen key, and leaves the others");
    input(OP1F_TURN, KNOB_SECOND, 15 * 1024); frame();   // page 4: lock everything
    check(state.params[LOCK] == 15, "page 4's second knob locks all four parts");
    before = state.patterns[3];
    input(OP1F_DOWN, PRESS0 + KNOB_RED); frame();
    check(same(before, state.patterns[3]), "with every part locked, generating changes nothing");
    input(OP1F_TURN, KNOB_SECOND, -15 * 1024); frame();
    Pattern all[KEYS]; for (int k = 0; k < KEYS; ++k) all[k] = state.patterns[k];
    input(OP1F_DOWN_SHIFT, PRESS0 + KNOB_BLUE); frame();
    bool every = true; for (int k = 0; k < KEYS; ++k) if (same(all[k], state.patterns[k])) every = false;
    check(every && state.bank[4].length == 8, "shift and the blue knob's press: a new pattern into every key, each key's own values kept");

    // Undo: the blue knob's press takes back the last change, a press or a whole turn, up to five of them.
    input(OP1F_DOWN, PRESS0 + KNOB_BLUE); frame();
    bool undone = true; for (int k = 0; k < KEYS; ++k) if (!same(all[k], state.patterns[k])) undone = false;
    check(undone, "the blue knob's press undoes the new pattern in every key");
    ms_now += 1000; frame();
    const i32 change_was = state.params[CHANGE];
    input(OP1F_TURN, KNOB_BLUE, 1024); frame(); input(OP1F_TURN, KNOB_BLUE, 1024); frame();
    check(state.params[CHANGE] == change_was + 2, "a turn over two frames");
    input(OP1F_DOWN, PRESS0 + KNOB_BLUE); frame();
    check(state.params[CHANGE] == change_was, "one press takes the whole turn back");
    KeyPattern line[8]; line[0] = state.bank[3];
    for (int i = 1; i < 8; ++i) { input(OP1F_DOWN, PRESS0 + KNOB_RED); frame(); line[i] = state.bank[3]; }
    for (int i = 0; i < 7; ++i) { input(OP1F_DOWN, PRESS0 + KNOB_BLUE); frame(); }
    check(same_key(state.bank[3], line[2]), "seven new patterns, seven undos: five are kept");
    check(state.undo_count == 0, "nothing more to undo");
    // The previous pattern: the third knob's press goes back through the key's last five, and undo takes that back too.
    for (int i = 3; i < 8; ++i) { input(OP1F_DOWN, PRESS0 + KNOB_RED); frame(); line[i] = state.bank[3]; }
    bool walks = true;
    for (int i = 6; i >= 2; --i) { input(OP1F_DOWN, PRESS0 + KNOB_THIRD); frame(); if (!same_key(state.bank[3], line[i])) walks = false; }
    check(walks, "the third knob's press brings back the chosen key's previous pattern, five times over");
    input(OP1F_DOWN, PRESS0 + KNOB_THIRD); frame();
    check(same_key(state.bank[3], line[2]), "a sixth press has nothing to bring back");
    input(OP1F_DOWN, PRESS0 + KNOB_BLUE); frame();
    check(same_key(state.bank[3], line[3]), "undo works on a pattern brought back");
    KeyPattern half = state.bank[3];
    input(OP1F_DOWN_SHIFT, PRESS0 + KNOB_THIRD); frame();
    check(state.bank[3].seeds.notes != half.seeds.notes && state.bank[3].seeds.gates == half.seeds.gates, "shift and the third knob: new notes, the same rhythm");
    half = state.bank[3];
    input(OP1F_DOWN_SHIFT, PRESS0 + KNOB_RED); frame();
    check(state.bank[3].seeds.notes == half.seeds.notes && state.bank[3].seeds.gates != half.seeds.gates, "shift and the red knob: a new rhythm, the same notes");

    // The settings file: written once things settle, read back by a fresh start.
    ms_now += 1200; frame();
    check(disk.count("acid.bin") && disk["acid.bin"].size() == (size_t)FILE_BYTES, "acid.bin written after a second's rest");
    i32 kept[PARAMS]; for (int i = 0; i < PARAMS; ++i) kept[i] = state.params[i];
    KeyPattern kept_keys[KEYS]; for (int k = 0; k < KEYS; ++k) kept_keys[k] = state.bank[k];
    std::memset(&state, 0, sizeof state);
    frame();
    bool back = state.chosen == 3; for (int i = 0; i < PARAMS; ++i) if (state.params[i] != kept[i]) back = false;
    for (int k = 0; k < KEYS; ++k) if (std::memcmp(&state.bank[k], &kept_keys[k], sizeof(KeyPattern))) back = false;
    check(back, "a fresh start reads every value, the chosen key and all 24 keys' patterns back from acid.bin");
    disk["acid.bin"][0] ^= 0xff; std::memset(&state, 0, sizeof state); frame();
    check(state.params[ACCENT] == LIMITS[ACCENT].first && state.bank[4].length == 16, "a damaged acid.bin is ignored: the first settings");

    // A file of the version before: its patterns stay, density and swing in the new measures.
    {
        std::memset(&state, 0, sizeof state); disk.clear(); frame();
        input(OP1F_TURN, KNOB_THIRD, -4 * 1024); frame(); ms_now += 1200; frame();
        u32 w[FILE_WORDS]; std::memcpy(w, disk["acid.bin"].data(), sizeof w);
        w[1] = 2; w[2 + SWING] = 40; w[2 + PARAMS + 1 + 4] = 13u | 12u << 8 | 7u << 16 | 3u << 24;
        std::memcpy(disk["acid.bin"].data(), w, sizeof w);
        std::memset(&state, 0, sizeof state); frame();
        check(state.bank[0].type == 13 && state.bank[0].density == 75 && state.bank[0].length == 7 && state.bank[0].range == 3 && state.params[SWING] == 30
              && state.bank[0].seeds.notes == w[2 + PARAMS + 1], "an acid.bin of the version before is read: density 12 of 16 is 75 %, swing 40 is 30");
        input(OP1F_TURN, KNOB_BLUE, 60 * 1024); input(OP1F_TURN, KNOB_THIRD, 90 * 1024); frame();
        ms_now += 1200; frame(); std::memset(&state, 0, sizeof state); frame();
        check(state.params[TYPE] == 64 && state.params[LENGTH] == 64 && state.patterns[state.chosen].length == 64, "type and steps turn up to 64, and are kept");
    }

    // A write the unit refuses is tried again at the next change, not at every frame.
    std::memset(&state, 0, sizeof state); disk.clear(); frame();
    write_fails = 1000; writes_tried = 0;
    input(OP1F_TURN, KNOB_BLUE, 1024); frame();
    ms_now += 1200; for (int i = 0; i < 100; ++i) frame(false);
    check(writes_tried == 1, "a refused write of acid.bin is not tried again at every frame");
    write_fails = 0;
    input(OP1F_TURN, KNOB_BLUE, 1024); frame(); ms_now += 1200; frame();
    check(writes_tried == 2 && disk.count("acid.bin"), "the next change writes acid.bin again");
    input(OP1F_TURN, KNOB_BLUE, -2 * 1024); frame();

    // Back to the first page and hold mode for the pictures.
    std::memset(&state, 0, sizeof state); disk.clear(); frame();
    check(state.params[MODE] == MODE_HOLD && mode_now == MODE_HOLD, "the first settings again: hold mode");
    // The page: four values and their names, the page names.
    page_texts.clear(); frame();
    check(page_says("make") && page_says("keys") && page_says("type") && page_says("steps") && page_says("key ") && page_texts.size() >= 12,
          "the page paints its tabs, four values and four names, and names the chosen key");
    {
        char text[16];
        value_text(text, sizeof text, TYPE, 33); check(!std::strcmp(text, "33 climb"), "the type shows its family's name");
        value_text(text, sizeof text, DENSITY, 70); check(!std::strcmp(text, "70%"), "density shows as a percentage");
        // The picture follows Clawd: one step on at every step played, over the loop's end too.
        key(true, 9, 50); frame();
        input(OP1F_TURN, KNOB_THIRD, 4 * 1024); frame();                      // 20 steps
        ticks(24); frame();
        int moves = 0, cuts = 0, turns = 0;
        for (int n = 0; n < 48; ++n) {
            const int before = runner.step;
            ticks(24); ms_now += 100; frame();
            if (runner.step != before) { if (runner.moved == STEP_PITCH && !runner.across) ++moves; else ++cuts; if (runner.step < before) ++turns; }
            check(runner.base == runner.step && runner.step == playing_step, "the step playing stands at Clawd's place");
        }
        check(moves == 48 && !cuts && turns == 2, "48 steps of a 20-step loop: the picture moves on by one step each, twice over the loop's end");
        state.params[DIRECTION] = DIR_RANDOM; state.params_dirty = 1; frame();
        int leaps = 0; cuts = 0;
        for (int n = 0; n < 200; ++n) {
            const int base = runner.base;
            ticks(24); ms_now += 100; frame();
            const int off = around(runner.step, runner.base, 20);
            check(off >= -BACK && off <= AHEAD, "in rand Clawd stays in sight");
            if (runner.base == base) ++leaps; else ++cuts;
        }
        check(leaps > cuts && cuts > 0, "in rand Clawd leaps about the steps in sight, and the picture moves when a leap goes out of it");
        key(true, 12, 53, true); key(false, 12, 53); page_texts.clear(); frame();
        check(page_says("  plays d1"), "a key chosen while another plays: the header names both");
        key(false, 9, 50); ticks(24); frame();
        check(around(0, 63, 64) == 1 && around(63, 0, 64) == -1 && around(1, 0, 2) == 1 && around(0, 0, 1) == 0, "the shorter way round a loop");
        key(true, 9, 50, true); key(false, 9, 50); state.params[DIRECTION] = DIR_FORWARD; state.params_dirty = 1; frame();
        input(OP1F_TURN, KNOB_THIRD, 90 * 1024); input(OP1F_TURN, KNOB_SECOND, 90 * 1024); frame();
        const int full = page_worst(acid_frame, frame_now, 200);
        std::printf("      page: at most %d paint calls with 64 steps at 100 %%\n", full);
        check(full <= PAGE_CALLS_MOST, "64 steps with every step a note take few enough paint calls");
        std::memset(&state, 0, sizeof state); disk.clear(); frame(); frame();
    }
    if (picture) {                                       // a picture of it stopped, and one part way through a hop
        key(true, 9, 50, true); key(false, 9, 50); frame();
        page_shot(acid_frame, frame_now, (std::string(picture) + "_stopped.page").c_str());
        key(true, 2, 43);
        for (int k = 0; k < 8 * 24 / 4 + 1; ++k) { ticks(4); frame(); }
        page_shot(acid_frame, frame_now, (std::string(picture) + ".page").c_str());
        key(false, 2, 43); ticks(24); frame();
    }
    const int worst = page_worst(acid_frame, frame_now, 200);
    std::printf("      page: at most %d paint calls a picture\n", worst);
    check(worst > 20 && worst <= PAGE_CALLS_MOST, "a picture takes few enough paint calls");
    // A run STOP: forgets the keys and stops.
    std::memset(&state, 0, sizeof state); disk.clear(); frame();
    key(true, 0, 40); ticks(96);
    acid_run(0, OP1F_RUN_STOP); sounding.clear();        // the base ends the pack's notes
    int e = ons(); ticks(96);
    check(ons() == e, "after a STOP nothing plays until a key comes again");
    key(false, 0, 40);
    key(true, 0, 40); ticks(48);
    check(ons() > e, "a key after the STOP plays again");
    key(false, 0, 40); ticks(24);
    check(doubled == 0 && unmatched == 0, "still no note begun twice, nothing called inside a masked section");
    (void)dir;
}

// ------------------------------------------------------------------ MIDI files to listen to

static void midi_files(const std::string& dir) {
    std::printf("-- MIDI files (96 ticks a quarter note) in %s\n", dir.c_str());
    struct Take { const char* file; i32 type, density, accent, gate, range, scale, swing; u32 seed; };
    static const Take takes[] = {
        { "01_classic_type16.mid", 16, 70, 70, 100, 2, 0, 50, 1 },
        { "02_classic_busy.mid", 14, 94, 60, 120, 2, 0, 50, 2 },
        { "03_sparse_type10.mid", 10, 50, 80, 90, 1, 0, 50, 3 },
        { "04_phrygian_slides.mid", 13, 75, 60, 170, 2, 1, 50, 4 },
        { "05_random_type1.mid", 1, 75, 50, 100, 3, 0, 50, 5 },
        { "06_swing_dorian.mid", 12, 75, 60, 100, 2, 2, 30, 6 },
        { "07_pentatonic_wide.mid", 9, 81, 60, 110, 4, 4, 50, 7 },
        { "08_blues_long_gates.mid", 12, 62, 70, 190, 2, 5, 42, 8 },
    };
    for (const Take& k : takes) {
        i32 p[PARAMS]; firsts(p);
        p[TYPE] = k.type; p[DENSITY] = k.density; p[ACCENT] = k.accent; p[GATE] = k.gate; p[RANGE] = k.range;
        p[SCALE] = k.scale; p[SWING] = k.swing;
        Seeds s; first_seeds(s, k.seed * 77u);
        Pattern pat; build(pat, s, p);
        Capture c = run_core(pat, p, 36, 96 * 4 * 4);     // four bars from C2
        write_midi(dir + "/" + k.file, c.ev, 124, k.file);
        std::printf("      %s: %d notes\n", k.file, (int)onsets(c).size());
    }
    // A morph: the same seeds, type 1 to 16, one bar each, then four bars with auto every bar.
    {
        i32 p[PARAMS]; firsts(p); p[DENSITY] = 75;
        Seeds s; first_seeds(s, 42);
        std::vector<Event> all;
        for (int type = 1; type <= 16; ++type) {
            p[TYPE] = type; Pattern pat; build(pat, s, p);
            Capture c = run_core(pat, p, 36, 96 * 4);
            for (Event e : c.ev) { e.at += (type - 1) * 96 * 4; all.push_back(e); }
        }
        write_midi(dir + "/09_type_1_to_16_morph.mid", all, 124, "type 1 to 16");
        std::printf("      09_type_1_to_16_morph.mid: the same seeds, type 1 to 16, a bar each\n");
    }
    {
        i32 p[PARAMS]; firsts(p); p[TYPE] = 15;
        std::vector<Event> all;
        for (u32 bar = 0; bar < 16; ++bar) {
            Seeds s; first_seeds(s, 1000 + bar); Pattern pat; build(pat, s, p);
            Capture c = run_core(pat, p, 36, 96 * 4);
            for (Event e : c.ev) { e.at += bar * 96 * 4; all.push_back(e); }
        }
        write_midi(dir + "/10_new_pattern_every_bar.mid", all, 124, "a new pattern every bar");
        std::printf("      10_new_pattern_every_bar.mid: 16 bars, a new pattern each bar (as auto 1 does)\n");
    }
}

// The six families from 17 on: each of a family's eight types for four bars, one 64-step pattern apiece.
static void midi_families(const std::string& dir) {
    for (int f = 2; f < 8; ++f) {
        std::vector<Event> all;
        for (int n = 0; n < 8; ++n) {
            i32 p[PARAMS]; firsts(p); p[LENGTH] = 64; p[TYPE] = f * 8 + n + 1;
            Seeds s; first_seeds(s, 7); Pattern pat; build(pat, s, p);
            Capture c = run_core(pat, p, 36, 96 * 16);
            for (Event e : c.ev) { e.at += (unsigned)n * 96 * 16; all.push_back(e); }
        }
        char file[48]; std::snprintf(file, sizeof file, "%d_%s_types_%d_to_%d.mid", 11 + f, TYPE_NAME[f], f * 8 + 1, f * 8 + 8);
        write_midi(dir + "/" + file, all, 124, file);
        std::printf("      %s: eight types, a 64-step pattern each\n", file);
    }
}

// A take the way the keys are played: four keys' patterns, a bar or two each, from one root.
static void midi_keys(const std::string& dir) {
    i32 p[PARAMS]; firsts(p); p[TYPE] = 14; p[ACCENT] = 70;
    Pattern bank[KEYS];
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        Seeds s; first_seeds(s, k);
        p[DENSITY] = 56 + (i32)(k % 4u) * 12; p[LENGTH] = (k & 1u) ? 8 : 16;
        build(bank[k], s, p);
    }
    static const int order[16] = { 0, 0, 3, 0, 5, 5, 3, 0, 7, 7, 5, 3, 0, 0, 10, 0 };   // the key held in each bar
    for (int change = 0; change < 2; ++change) {
        p[CHANGE] = change ? CHANGE_BAR : CHANGE_STEP;
        Capture c; Out out = { &c, cap_on, cap_off };
        Player pl; reset(pl); start(pl, 0, 0);
        // The key is pressed half a beat before each bar line, as a hand does.
        for (c.now = 0; c.now < 96u * 4u * 16u; ++c.now) tick(pl, bank, order[((c.now + 48u) / 384u) & 15u], p, 36, c.now, out);
        stop(pl, out);
        const char* file = change ? "12_keys_change_bar.mid" : "11_keys_change_step.mid";
        write_midi(dir + "/" + file, c.ev, 124, file);
        std::printf("      %s: 16 bars over five keys' patterns, %d notes\n", file, (int)onsets(c).size());
    }
}

// Pictures of the page while keys are played, one every 8 pulses (40 ms at 124 beats a minute), for a film of it:
// key G chosen with shift, its type and steps turned up, then held for almost two bars, then B.
static void film(const std::string& dir) {
    std::memset(&state, 0, sizeof state); disk.clear(); frame();
    int shot = 0;
    auto roll = [&](unsigned pulses) {
        for (unsigned n = 0; n < pulses; n += 8) {
            for (int i = 0; i < 8; ++i) {
                Op1fTick t; std::memset(&t, 0, sizeof t);
                t.bytes = 32; t.count = clock_now; t.pulse = clock_now % 48; t.tempo = 12000; t.us = 5208;
                acid_tick(&t); ++clock_now;
            }
            ms_now += 24; frame();                           // frame() itself adds 16
            char name[32]; std::snprintf(name, sizeof name, "/%04d.page", shot++);
            page_shot(acid_frame, frame_now, (dir + name).c_str());
        }
    };
    while (clock_now % 96) ++clock_now;
    key(true, 2, 43, true); roll(48); key(false, 2, 43);
    for (int k = 0; k < 24; ++k) { input(OP1F_TURN, KNOB_BLUE, 1024); roll(8); }              // to type 34, a climb
    for (int k = 0; k < 24; ++k) { input(OP1F_TURN, KNOB_THIRD, 2 * 1024); roll(8); }         // to 64 steps
    roll(192);
    key(true, 2, 43); roll(96 * 7);
    key(true, 6, 47); roll(96 * 3);
    key(false, 6, 47); key(false, 2, 43); roll(96);
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : ".";
    test_core();
    test_player();
    test_pack(dir, argc > 2 ? argv[2] : 0);
    midi_files(dir);
    midi_keys(dir);
    midi_families(dir);
    if (argc > 3) film(argv[3]);
    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
