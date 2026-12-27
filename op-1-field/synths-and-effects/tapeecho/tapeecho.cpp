// tape echo for the OP-1 Field: an effect in the unit's own lists of effects (a sound's, shift and T3, and the
// master's on the mixer), through level 8 of open-field's base. A tape echo in time with the tempo. It changes no
// place of the firmware and names no address of it. MIT, this repository.
//
//   time      the blue knob: 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4., 1/2 of the unit's tempo.
//             A new time is slid to, as a tape machine changes speed: the repeats bend in pitch on the way. 1/8.
//   feedback  the second knob: 0 to 98 hundredths. The loop soft-clips, so a lot of it thickens, not clips. 55
//   tone      the third knob: what each trip round the loop does to a repeat. 0 dark (the top goes, down to about
//             400 Hz), 50 open, 100 thin (the bottom goes, up to about 1.2 kHz). 35
//   mix       the red knob: 0 the sound as it came (bit for bit), 100 echo only. 35
//   shift     and the four knobs: how much of tape tracks 1 to 4 goes into the effect, as the master's (fx.h). 100 each
// The tape's speed wanders a little by itself (wow and flutter), more audible on each repeat.
// Switched off (T3 on its page), the repeats ring out and nothing new goes in; once silent it does nothing.
//
// The sound is fxcore.h's echo: one 16-bit line in the middle, both sides hear it alike. Working memory: 256 KiB a
// place, 2.97 s. A time longer than that is halved until it fits.
// On the audio thread: no allocation, no file, no call, nothing divided, no 64-bit product.
#include "build_r6e_card.h"
#include "fx.h"
#include "scene.h"

using namespace clawd;

enum { ASK = 0, VALUES = 4 };
enum { TIME = 0, FEEDBACK = 1, TONE = 2, MIX = 3 };
enum { STATE_BYTES = 262144, HEAD_BYTES = 256, LINE = (STATE_BYTES - HEAD_BYTES) / 2 };
static_assert(sizeof(fxc_echo) <= HEAD_BYTES, "the echo's head fits in front of its line");

extern "C" const Op1fCard op1f_card_clawd_tape_echo OP1F_NAMED("op1f_card_clawd_tape_echo");

static fx::Scratch scratch;
static fx::Seen seen;
static fx::Sends sends;                                 // the master's, the one place the four sends work
static fx::Turns turns;

extern "C" void tapeecho_process(const Op1fEffectBlock* now) OP1F_NAMED("tapeecho_process");
extern "C" void tapeecho_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)fx::BLOCK_LEVEL_8 || now->state == 0) return;
    fxc_echo* echo = (fxc_echo*)now->state;
    if (now->fresh) fxc_echo_start(echo, (short*)now->state + HEAD_BYTES / 2, LINE);
    const u32 on = now->on;
    if (!on && fxc_echo_silent(echo)) return;
    const int* v = now->values;
    const u32 time = fxc_frames(fx::tick_q8(now->period), fxc_length_ticks[fx::held(v[TIME], 0, FXC_LENGTHS - 1)], LINE - FXC_ECHO_MARGIN);
    const int feedback = fx::q15(fx::held(v[FEEDBACK], 0, 98));
    int tone = fx::q15(fx::held(v[TONE], 0, 100));
    if (tone > 32767) tone = 32767;
    const u32 mix = fx::gain(fx::held(v[MIX], 0, 100)), keep = on ? (u32)fx::UNITY - mix : (u32)fx::UNITY;
    const u32 frames = now->frames > (u32)fx::FRAMES ? (u32)fx::FRAMES : now->frames;
    int* left = now->left;
    int* right = now->right;
    const u32 loud = fx::take(scratch, left, right, frames);
    fx::hold_back(sends, scratch, now, frames, now->fresh != 0);
    fxc_echo_block(echo, scratch.left, scratch.right, frames, time, feedback, tone, (int)on);
    if (mix != 0)
        for (u32 i = 0; i < frames; ++i) {
            const int wet = fx::scaled(scratch.left[i] << 16, mix);
            left[i] = fx::add(fx::scaled(left[i], keep), wet);
            right[i] = fx::add(fx::scaled(right[i], keep), wet);
        }
    if (now->place == seen.where) {
        if (loud > seen.loud) seen.loud = loud;
        seen.period = now->period;
        seen.time = (u32)echo->time >> 8;
    }
}

// ---------------------------------------------------------------- the page, on the display thread

extern "C" void tapeecho_shown(unsigned where, unsigned how) OP1F_NAMED("tapeecho_shown");
extern "C" void tapeecho_shown(unsigned where, unsigned how) {
    seen.where = where;
    seen.how = how;
}

static const char* const NAMES[VALUES] = {"time", "feedback", "tone", "mix"};
static struct { fx::Ear ear; u32 stood, last; scene::Turning run, reels; } page;

// A spool: as much tape wound on it as `wound` (0 to 256), its three spokes at `turn`.
static void spool(void* canvas, int cx, int cy, int wound, int turn, unsigned tape, unsigned dark) {
    static const signed char HALF[4] = {12, 17, 20, 21};          // a black disc in four bands
    for (int k = 0; k < 4; ++k) {
        const int w = HALF[3 - k] + 2;
        op1f_paint_box(canvas, cx - w, cy - 23 + (3 - k) * 6, 2 * w, 2 * (23 - (3 - k) * 6), BLACK);
    }
    screen::circle(canvas, cx, cy, 21, 1, MID);
    const int r = 8 + ((wound * 9) >> 8);
    screen::circle(canvas, cx, cy, r, 3, dark);
    screen::circle(canvas, cx, cy, r + 2, 2, tape);
    for (int k = 0; k < 3; ++k) {
        const int a = turn + k * 21845, c = cosine(a), n = sine(a);
        op1f_paint_line(canvas, cx + ((c * 2) >> 14), cy + ((n * 2) >> 14), cx + ((c * 7) >> 14), cy + ((n * 7) >> 14), 2, LIGHT);
    }
}

enum { HEAP_X = 302, HEAP_HALF = 178, SOUTH = scene::BOTTOM, HIGH = scene::BOTTOM - scene::TOP, BENDS = 34, STRIDE = 241 };
enum { RADIAN = 10430 };

// The heap of tape: how high its top is over the page, always on the move.
struct Heap {
    int pile, rows, kick, run, slow, wave_a, wave_b, wave_k;
    static int bell(int x) {                                  // 256 over its middle, 0 at its ends
        const int u = ((x - HEAP_X) * 368) >> 8;
        return scene::up_to(256 - ((u * u) >> 8), 256);
    }
    int wobble(int x) const {
        return (sine(x * 254 + wave_a) * 4 + sine(x * 453 - wave_b) * 3 + ((sine(x * 360 + wave_k) * kick) >> 5)) >> 14;
    }
    int crest(int x) const {
        const int up = bell(x);
        return SOUTH - 4 - ((((pile * up) >> 8) * (256 + ((slow * 31) >> 14))) >> 8) - ((wobble(x) * up) >> 8);
    }
};
struct Dot { int x, y; };

// One coil of the heap, from its feet (row 0) up: `along` runs 0 to 256 from one end to the other.
struct Coil {
    const Heap* heap;
    int row, share, half, lift, ring, phase, loops, wind;
    Coil(const Heap& h, int r, u32 ms) : heap(&h), row(r) {
        share = (int)udiv((u32)r << 8, (u32)h.rows);
        half = 166 - ((166 * share) >> 9);
        lift = (h.pile * (26 + share)) >> 8;
        ring = (int)udiv((u32)h.pile * 3u, (u32)h.rows * 4u) + 8;
        ring = (ring * (256 + ((sine(r * 23989 + spin(ms, 4450u)) * 64) >> 14))) >> 8;
        loops = share > 128 ? 3 : 4;
        phase = (r & 1 ? h.run : -h.run) + r * 17731;
        wind = h.run;
    }
    Dot at(int along) const {
        const int e = row & 1 ? 256 - along : along, a = e * 256 * loops + phase;
        const int r = ring + ((((ring * heap->kick) >> 8) * sine(e * 367 + row * RADIAN)) >> 15);
        const int x = HEAP_X - half + ((2 * half * e) >> 8) + ((cosine(a) * r) >> 13);
        Dot d;
        d.x = x + ((sine(along * 367 + row * RADIAN - wind) * 4) >> 14);
        const int up = Heap::bell(x);
        d.y = SOUTH - 6 - ((lift * (64 + ((up * 3) >> 2))) >> 8) - ((ring * 5) >> 3) + ((sine(a) * r) >> 14) - ((heap->wobble(x) * share) >> 8);
        if (d.y > SOUTH - 4) d.y = SOUTH - 4;
        return d;
    }
};
// The tape's flight from the machine's slot over to the heap.
struct Flight {
    int from_x, from_y, to_x, to_y, high, run;
    Dot at(int along) const {
        const int arch = (along * (256 - along)) >> 6;        // 0, 256 halfway, 0
        Dot d;
        d.x = from_x + (((to_x - from_x) * along) >> 8) + ((sine(along * 326 - run - (run >> 1)) * ((7 * along) >> 5)) >> 17);
        d.y = from_y + (((to_y - from_y) * along) >> 8) - ((high * arch) >> 8) + ((((sine(along * 448 - 3 * run) * 5) >> 7) * arch) >> 15);
        if (d.y < scene::TOP + 2) d.y = scene::TOP + 2;
        return d;
    }
};
// Tape along a path: a dark edge under it, then the tape.
template <typename Path> static void ribbon(void* canvas, const Path& path, int bends, int stride, unsigned colour, unsigned edge) {
    Dot was = path.at(0);
    for (int i = 1; i <= bends; ++i) {
        const Dot is = path.at((i * stride) >> 5);
        op1f_paint_line(canvas, was.x, was.y + 3, is.x, is.y + 3, 2, edge);
        op1f_paint_line(canvas, was.x, was.y, is.x, is.y, 4, colour);
        was = is;
    }
}
// A sound on its way down the tape: a bright bulge with a tail.
template <typename Path> static void bulge(void* canvas, const Path& path, int along, int strong) {
    for (int i = 5; i >= 0; --i) {
        const int e = along - i * 6;
        if (e < 0) continue;
        const Dot d = path.at(e);
        const int z = ((i ? 8 - i : 12) * (140 + ((strong * 154) >> 8))) >> 8;
        op1f_paint_box(canvas, d.x - (z >> 1), d.y - (z >> 1), z, z, scene::grey(i > 2 ? strong >> 1 : strong < 128 ? 128 : strong));
    }
}

// The haze over the heap, which thumps with each sound, and the machine's own dots.
struct Haze {
    int middle, bright, y;
    void row(int at) { y = at; }
    int operator()(int x) const {
        if (x < 128 && y < 124) return y < 48 ? 150 : 128 - ((y - 40) * 3 >> 2);
        const int far = scene::far(((x - HEAP_X) * 5) >> 3, y - middle), v = ((133 - far) * bright) >> 8;
        return v < 0 ? 0 : v;
    }
};

// The tape has got out: the machine at the left whips it over in an arc to a heap that never lies still, as deep as
// the feedback. Clawd stands on the heap, whirls a loop of it overhead, and is thrown up by every sound. The sound runs
// down the tape as a bright bulge: to the heap in the time the echo takes, then down one coil of it a repeat, dimmer
// by the feedback. Tone colours the tape: brown dark, tan open, blue thin.
static void paint(void* canvas, u32 ms, u32 where, u32 how, bool shift) {
    int value[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        value[i] = 0;
        op1f_param_heard(&op1f_card_clawd_tape_echo, ASK, where, i, &value[i]);
    }
    const bool off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    const int length = fx::held(value[TIME], 0, FXC_LENGTHS - 1), ticks = fxc_length_ticks[length];
    const int feedback = fx::q15(fx::held(value[FEEDBACK], 0, 98)), tone = fx::held(value[TONE], 0, 100);
    page.ear.listen(seen, ms);
    const u32 since = off ? 60000u : page.ear.since(ms);
    u32 every = fx::ticks_ms(seen.period ? seen.period : 60211200u, (u32)ticks);
    if (every < 1u) every = 1u;
    u32 dt = ms - page.last;
    if (dt > 200u) dt = 40u;
    page.last = ms;
    if (off) dt = 0;

    const unsigned tape = tone < 40 ? OCHRE : tone > 60 ? LIGHT_BLUE : LIGHT_OCHRE, deep = tone < 40 ? OP1F_COLOUR(0x5c, 0x43, 0x27) : tone > 60 ? BLUE : OCHRE;
    const unsigned edge = OP1F_COLOUR(0x1a, 0x12, 0x0b);
    const u32 still = off ? 0u : ms;                                     // switched off, nothing moves
    Heap heap;
    heap.kick = fade(since, 170u) >> 7;
    heap.pile = 18 + ((feedback * 55) >> 15);
    heap.rows = 2 + ((feedback * 4 + 16384) >> 15);
    heap.run = page.run.step(dt, 260u + (every >> 1));
    heap.slow = sine(spin(still, 2967u));
    heap.wave_a = spin(still, 6357u);
    heap.wave_b = spin(still, 8613u);
    heap.wave_k = spin(since < 4000u ? since : 4000u, 59336u);
    const int turn = page.reels.step(dt, 60u + ((every * 3u) >> 3)), top = heap.crest(HEAP_X);

    Haze haze;
    haze.middle = top - 16;
    haze.bright = 141 + ((heap.kick * 141) >> 8);
    // the machine shakes when a sound goes in
    const int shake = (sine(spin(ms, 190720u)) * heap.kick) >> 21, mx = 6 + shake, my = 41 + (heap.kick >> 7);
    scene::dots(canvas, 0, 480, scene::TOP, SOUTH, haze);
    const int wound = 256 - ((feedback * 180) >> 15);
    spool(canvas, mx + 32, my + 30, wound, turn, tape, deep);
    spool(canvas, mx + 88, my + 30, 306 - wound, turn + (turn >> 3), tape, deep);
    op1f_paint_box(canvas, mx + 24, my + 60, 72, 12, BLACK);
    for (int i = 0; i < 9; ++i) op1f_paint_box(canvas, mx + 27 + i * 7, my + 63, 5, 6, i * 28 < heap.kick ? (i > 6 ? RED : LIGHT) : DIM);

    // the coils behind Clawd
    const int behind = (heap.rows * 141) >> 8;
    for (int r = 1; r <= behind; ++r) ribbon(canvas, Coil(heap, r, still), BENDS, STRIDE, r & 1 ? tape : deep, edge);

    // Clawd on the heap
    Pose pose;
    pose.phones = 1;
    const bool up = since < 420u;
    int off_ground = 0;
    if (up) {
        off_ground = jump(pose, since, 24, 4, 150u, 170u);
        pose.left = pose.right = 3;
        pose.eyes = HAPPY;
    } else {
        const int swing = off ? 0 : sine(spin(ms, 15706u)) >> 13;
        pose.left = 1 + swing;
        pose.right = 1 - swing;
        pose.eyes = off || blink(ms) ? SHUT : OPEN;
    }
    lean(pose, sine(spin(still, 7629u)) >> 6, 4);
    const int cx = HEAP_X - 24 + ((sine(spin(still, 3814u)) * 17) >> 14);
    const int cy = scene::up_to(top - 26 - off_ground, SOUTH - 40);
    body(canvas, cx, cy, 4, pose);

    // the loop it whirls
    const int whirl = spin(still, 11609u), wide = 36 + ((heap.kick * 12) >> 8), lx = cx + 24, ly = cy - 12 < scene::TOP + 9 ? scene::TOP + 9 : cy - 12;
    Dot was = {0, 0};
    for (int i = 0; i <= 20; ++i) {
        const int a = i * 3277 + whirl, c = cosine(a), n = sine(a);
        const Dot is = {lx + ((c * (wide + ((sine(3 * i * 3277 + whirl) * 4) >> 14))) >> 14), ly + ((n * 8 + cosine(2 * i * 3277 + whirl) * 2) >> 14)};
        if (i) op1f_paint_line(canvas, was.x, was.y, is.x, is.y, 3, n < 0 ? deep : tape);
        was = is;
    }
    op1f_paint_line(canvas, cx + 54, cy + (up ? 4 : 14), lx + ((cosine(whirl) * wide) >> 14), ly + ((sine(whirl) * 8) >> 14), 3, tape);

    // the coils in front, and the flight over
    for (int r = behind + 1; r < heap.rows; ++r) ribbon(canvas, Coil(heap, r, still), BENDS, STRIDE, r & 1 ? tape : deep, edge);
    ribbon(canvas, Coil(heap, 0, still), BENDS, STRIDE, tape, edge);
    Flight flight;
    flight.from_x = mx + 120;
    flight.from_y = my + 44;
    flight.to_x = HEAP_X - 10;
    flight.to_y = top;
    flight.high = 28 + ((sine(spin(still, 5563u)) * 13) >> 14) + ((heap.kick * 10) >> 8);
    flight.run = heap.run;
    ribbon(canvas, flight, 16, 512, tape, edge);
    op1f_paint_box(canvas, mx + 116, my + 37, 8, 14, since < 140u ? RED : GREY);

    // each sound on its way
    for (u32 n = 0; n < (u32)fx::Ear::STARTS && !off; ++n) {
        if (!page.ear.at[n]) continue;
        u32 age = ms - page.ear.at[n];
        int level = 32767;
        for (int trip = 0; trip <= heap.rows && level > 2000; ++trip) {
            if (age < every) {
                const int along = (int)udiv(age << 8, every), strong = level >> 7;
                if (!trip) { bulge(canvas, flight, along, strong); break; }
                const Coil coil(heap, heap.rows - trip, still);
                bulge(canvas, coil, along, strong);
                if (age < 260u) {                                       // sparks where a repeat sets off
                    const Dot d = coil.at(0);
                    const int open = ((int)age * (128 + strong)) >> 10;
                    for (int i = 0; i < 8; ++i) {
                        const int a = 32768 + i * 4681;
                        op1f_paint_box(canvas, d.x + ((cosine(a) * open) >> 13), d.y + ((sine(a) * open) >> 14), 3, 3, scene::grey(strong));
                    }
                }
                break;
            }
            age -= every;
            level = (level * feedback) >> 15;
        }
    }
    // snippets of tape in the air after a sound
    if (since < 900u)
        for (u32 i = 0; i < 8u; ++i) {
            const int far = (int)(since * 73u) >> 8, aim = scatter(page.ear.last, i) - 128;
            const int x = HEAP_X + ((aim * far) >> 7), y = top - (((97 * far) >> 8) * (384 - ((far * 346) >> 8)) >> 8), a = spin(ms, 29665u) + (int)i * RADIAN;
            const int dx = (cosine(a) * 5) >> 14, dy = (sine(a) * 4) >> 14;
            if (y > scene::TOP + 4 && y < SOUTH - 4) op1f_paint_line(canvas, x - dx, y - dy, x + dx, y + dy, 2, i & 1u ? tape : deep);
        }

    clawd::header(canvas, "clawd tape echo", fxc_length_name[length], shift, off);
    if (shift) { fx::send_slots(canvas, &op1f_card_clawd_tape_echo, ASK, where); return; }
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        screen::Text t;
        if (i == (u32)TIME) t.put(fxc_length_name[length]);
        else if (i == (u32)TONE) t.put(tone < 40 ? "dark " : tone > 60 ? "thin " : "open ").put(tone);
        else t.put(value[i]).put("%");
        const int most = i == (u32)TIME ? FXC_LENGTHS - 1 : i == (u32)FEEDBACK ? 98 : 100;
        clawd::slot(canvas, i, NAMES[i], (int)udiv((u32)fx::held(value[i], 0, most) << 10, (u32)most), t.s);
    }
}

extern "C" void tapeecho_frame(const Op1fFrame* now) OP1F_NAMED("tapeecho_frame");
extern "C" void tapeecho_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)fx::FRAME_LEVEL_4) return;
    if (!page.stood && op1f_page_stand_in(&op1f_card_clawd_tape_echo, ASK, 0)) page.stood = 1;
    const u32 how = seen.how, where = seen.where;
    turns.apply(&op1f_card_clawd_tape_echo, ASK, where);
    if (now->page == &op1f_card_clawd_tape_echo && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, where, how, now->shift != 0);
}

// Shift and a knob on the page: how much of that tape track the effect hears. Everything else is the unit's.
extern "C" int tapeecho_input(const Op1fInput* e) OP1F_NAMED("tapeecho_input");
extern "C" int tapeecho_input(const Op1fInput* e) { return turns.note(e); }
