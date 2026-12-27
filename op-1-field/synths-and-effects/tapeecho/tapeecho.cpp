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

enum { SOUTH = scene::BOTTOM, FLOOR = SOUTH - 6, UNIT = 4, LOOPS = 4, POINTS = 152, WIDE = 5 };
// A sine whose angle goes on by a radian every `ms` milliseconds, from `at` thousandths of a radian; Q8.
static int sway(u32 now, u32 ms, int at) { return sine(spin(now, udiv(2670177u, ms)) + ((at * 10430) >> 10)) >> 6; }

// A sound on its way round: how far along the tape (0 to 4096), and how strong it still is (0 to 256).
struct Sound { int along, strong; };

// The strand of tape: a run of points from the machine's lower slot round to its upper one, and how far along each lies.
struct Strand {
    short x[POINTS], y[POINTS], far[POINTS];
    int count;
    void put(int px, int py) {
        if (count >= POINTS) return;
        px = clamp(px, 4, 474);
        py = clamp(py, scene::TOP + 4, FLOOR - 3);
        far[count] = (short)(count ? far[count - 1] + scene::far(px - x[count - 1], py - y[count - 1]) : 0);
        x[count] = (short)px;
        y[count++] = (short)py;
    }
    // A curve on from the last point, pulled towards b and c on its way to d.
    void curve(int bx, int by, int cx, int cy, int dx, int dy, int steps, int step) {      // step: 64 / steps
        const int ax = x[count - 1], ay = y[count - 1];
        for (int i = 1; i <= steps; ++i) {
            const int q = i * step, u = 64 - q, a = u * u * u, b = 3 * u * u * q, c = 3 * u * q * q, d = q * q * q;
            put((a * ax + b * bx + c * cx + d * dx) >> 18, (a * ay + b * by + c * cy + d * dy) >> 18);
        }
    }
    int length() const { return far[count - 1]; }
    // The place `v` px along it, and the segment that is in.
    int at(int v, int& px, int& py) const {
        int i = 1;
        while (i < count - 1 && far[i] < v) ++i;
        const int wide = far[i] - far[i - 1], part = wide > 0 ? (int)udiv((u32)clamp(v - far[i - 1], 0, wide) << 8, (u32)wide) : 0;
        px = x[i - 1] + (((x[i] - x[i - 1]) * part) >> 8);
        py = y[i - 1] + (((y[i] - y[i - 1]) * part) >> 8);
        return i;
    }
    // Its points `from` to `to`: each piece with a black edge, so that it passes over what lies under it.
    void paint(void* canvas, int from, int to, unsigned tape) const {
        for (int i = from + 1; i <= to; ++i) {
            op1f_paint_line(canvas, x[i - 1], y[i - 1], x[i], y[i], WIDE + 3, BLACK);
            if (i > from + 1) op1f_paint_line(canvas, x[i - 2], y[i - 2], x[i - 1], y[i - 1], WIDE, tape);
        }
        op1f_paint_line(canvas, x[to - 1], y[to - 1], x[to], y[to], WIDE, tape);
    }
    // Dark ticks across it, which show it running, and the sounds on it, between its points `from` and `to`.
    void running(void* canvas, int from, int to, int run, unsigned dark, const Sound* sound, int sounds) const {
        const int all = length();
        for (int v = far[from] + 16 - ((far[from] - run) & 15); v < far[to]; v += 16) {
            int px, py;
            const int i = at(v, px, py), dx = scene::size(x[i] - x[i - 1]), dy = scene::size(y[i] - y[i - 1]);
            if (dx > dy) op1f_paint_box(canvas, px, py - 1, 1, 3, dark); else op1f_paint_box(canvas, px - 1, py, 3, 1, dark);
        }
        for (int n = 0; n < sounds; ++n) {
            const int v = (sound[n].along * all) >> 12, strong = sound[n].strong;
            if (v < far[from] || v >= far[to]) continue;
            for (int i = 5; i >= 0; --i) {
                const int e = v - i * 8;
                if (e < far[from]) continue;
                int px, py;
                at(e, px, py);
                const int z = ((i ? 7 - (i >> 1) : 11) * (150 + ((strong * 106) >> 8))) >> 8;
                op1f_paint_box(canvas, px - (z >> 1), py - (z >> 1), z, z, scene::grey(i ? (strong * 5) >> 3 : strong < 128 ? 128 : strong));
            }
        }
    }
};

// The room, in halftone: it glows round Clawd, rolls in hills, and every sound sends a ring out through it. The machine's
// case is dots too.
struct Room {
    int cx, cy, glow, ring, ringing, y;
    short hill[80];
    u32 ms;
    void row(int at) { y = at; }
    int operator()(int x) const {
        if (x < 132 && y > 40 && y < 126) return y < 48 ? 205 : 96 - ((y - 48) >> 1);
        const int from = scene::far(((x - cx) * 184) >> 8, y - cy), over = scene::size(from - ring);
        int v = 31 + ((scene::up_to(159 - ((from * 328) >> 8), 256) * glow) >> 8);
        if (over < 11) v += ((11 - over) * ringing) >> 3;
        const int column = (int)((u32)(x * 10923) >> 16), deep = y - hill[column];
        if (deep > 0) v += 26 + (deep > 14 ? 30 : deep * 2);
        else {
            const int k = scatter((u32)column, (u32)y);
            if (k > 249) v = 128 + ((sine((int)spin(ms, 6675u) + k * 9000 + x * 400) * 100) >> 14);
        }
        return y > FLOOR + 1 ? 190 : v > 220 ? 220 : v;
    }
};

// Clawd keeps a loop of tape going. One strand leaves the machine at the bottom, runs along the floor and up over Clawd,
// who feeds it back in at the top in loops. The loops are alive: each grows and shrinks and goes from round to wide to
// tall by itself, and a sound that comes through blows it open. A sound rides the strand all the way round in the time
// the echo takes, and goes back in to be heard; then round again, dimmer by the feedback. Time takes Clawd further from
// the machine, feedback adds loops, tone colours the tape: brown dark, tan open, blue thin.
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

    const unsigned tape = tone < 40 ? OCHRE : tone > 60 ? LIGHT_BLUE : LIGHT_OCHRE;
    const unsigned dark = tone < 40 ? OP1F_COLOUR(0x4a, 0x36, 0x20) : tone > 60 ? BLUE : OCHRE;
    const u32 still = off ? 0u : ms;                                     // switched off, nothing moves
    const int kick = fade(since, 170u) >> 7;                            // 256 as a sound comes in, dying away
    page.run.step(dt, 60u + (every >> 4));
    const int turn = page.reels.step(dt, 60u + ((every * 3u) >> 3));

    // the sounds on their way
    Sound sound[fx::Ear::STARTS];
    int sounds = 0, repeat = 0;
    for (u32 n = 0; n < (u32)fx::Ear::STARTS && !off; ++n) {
        if (!page.ear.at[n]) continue;
        u32 age = ms - page.ear.at[n];
        int level = 32767, trips = 0;
        while (age >= every && level > 2000) {
            age -= every;
            if (trips++) level = (level * feedback) >> 15;
        }
        if (trips && age < 200u && level > 2000) {                       // it has just gone back in, and is heard
            const int heard = ((level >> 7) * (200 - (int)age)) >> 8;
            if (heard > repeat) repeat = heard;
        }
        if (age >= every || (trips && ((level * feedback) >> 15) < 2000)) continue;
        Sound& one = sound[sounds++];
        one.along = (int)udiv(age << 10, every) << 2;
        one.strong = (trips ? (level * feedback) >> 15 : level) >> 7;
    }

    // Clawd, thrown up a little by each sound
    Pose pose;
    pose.phones = 1;
    const bool up = since < 420u;
    int off_ground = 0;
    if (up) {
        off_ground = jump(pose, since, 14, UNIT, 150u, 170u);
        pose.left = 3;
        pose.right = 2;
        pose.eyes = HAPPY;
    } else {
        pose.left = 2 + (off ? 0 : sway(ms, 170u, 0) >> 7);
        pose.right = 1;
        pose.eyes = off || blink(ms) ? SHUT : OPEN;
    }
    lean(pose, sway(still, 350u, 0) >> 1, UNIT);
    const int cx = 276 + length * 11 + ((sway(still, 900u, 0) * 3) >> 8), head = FLOOR - 10 * UNIT - off_ground;

    const int shake = (sine(spin(ms, 190720u)) * kick) >> 21, mx = 6 + shake, my = 41;
    const int slot = mx + 126, out_y = my + 72, in_y = my + 17;

    // the strand: along the floor, up behind Clawd, over to the hand
    static Strand strand;
    strand.count = 0;
    strand.put(slot, out_y);
    strand.curve(slot + 16, out_y, slot + 10, FLOOR - 5, slot + 30, FLOOR - 5, 8, 8);
    const int start = strand.x[strand.count - 1];
    for (int i = 1; i <= 8; ++i) {
        const int ripple = sine(i * 12288 - (int)spin(still, 10270u)) >> 8;
        strand.put(start + (((cx + 8 - start) * i) >> 3), FLOOR - 5 - ((scene::size(ripple) * (2 + (kick >> 6)) * (i < 8)) >> 6));
    }
    const int split = strand.count + 5;                                   // from here on it lies in front of Clawd
    strand.curve(cx + 38, FLOOR - 5, cx + 52, FLOOR - 8, cx + 40, head + 16, 8, 8);
    const int arch = ((17 + ((sway(still, 830u, 0) * 10) >> 8)) + ((kick * 10) >> 8)), side = 6 + ((sway(still, 620u, 1000) * 6) >> 8);
    const int hand_x = cx - 36, hand_y = head + (up ? 2 : 10) + (sway(still, 170u, 0) >> 6);
    strand.curve(cx + 44 + side, head - arch - 6, cx - 26 - (side >> 1), head - arch - 10, hand_x, hand_y, 8, 8);

    // the way back: a slack line with whole loops laid in it
    int loops = 1 + ((feedback * 3 + 16384) >> 15);
    const int across = hand_x - slot, room = (int)udiv((u32)across, 36u);
    if (loops > room) loops = room < 1 ? 1 : room;
    if (loops > (int)LOOPS) loops = LOOPS;
    const int share = (int)udiv(65536u, (u32)(loops * 256 + 141));       // a loop's share of the line, Q8
    const int gap = (across * share) >> 8, slack = 12 + ((21 * (256 + sway(still, 1150u, 0))) >> 9), wind = (int)spin(still, 14053u);
    int from = 0;
    for (int l = 0; l <= loops; ++l) {
        const int to = l < loops ? ((l * 256 + 159) * share) >> 8 : 256;
        int px = 0, py = 0;
        for (int i = 1; i <= 4; ++i) {
            const int q = from + (((to - from) * i) >> 2), bow = sine(q << 7);
            px = hand_x - ((across * q) >> 8);
            py = hand_y + (((in_y - hand_y) * q) >> 8) + ((slack * bow) >> 14) + (((sine(q * 285 - wind) >> 7) * bow) >> 20);
            strand.put(px, py);
        }
        if (l == loops) break;
        int open = 0;                                                       // a sound that comes through
        for (int n = 0; n < sounds; ++n) {
            const int near = 56 - scene::size((((sound[n].along - 2294) * 145) >> 10) - to);
            if (near > 0 && near * sound[n].strong > open) open = near * sound[n].strong;
        }
        open = (open * 5) >> 8;                                             // to about 256
        const int big = 190 + ((sway(still, 470u, -2100 * l) * 77) >> 8) + ((open * 154) >> 8) + ((kick * 51) >> 8);
        const int shape = sway(still, 690u, 2400 * l), tilt = (sway(still, 880u, 1700 * l) * 77) >> 8;
        const int wide = clamp((((big * 19) >> 8) * (512 + shape)) >> 9, 9, (gap * 159) >> 8);
        const int tall = clamp((((big * 21) >> 8) * (569 - shape)) >> 9, 9, (py - scene::TOP - 6) >> 1);
        for (int i = 1; i <= 16; ++i) {
            const int a = i * 4096, rise = ((16384 - cosine(a)) * tall) >> 14;
            strand.put(px - ((sine(a) * wide) >> 14) + ((rise * tilt) >> 8) - (i >> 2), py - rise);
        }
        from = to + (int)udiv(4u << 8, (u32)across);
    }

    static Room picture;
    picture.cx = cx;
    picture.cy = FLOOR - 7 * UNIT;
    picture.glow = 184 + ((kick * 102) >> 8);
    picture.ring = since < 900u ? (int)(since * 61u) >> 8 : -99;
    picture.ringing = since < 900u ? ((900 - (int)since) * 84) >> 10 : 0;
    picture.ms = still;
    for (int i = 0; i < 80; ++i)
        picture.hill[i] = (short)(scene::TOP + 65 + ((sine(i * 1098 + (int)spin(still, 513u)) * 15 + sine(i * 2721 - (int)spin(still, 685u)) * 9) >> 14));
    scene::dots(canvas, 0, 480, scene::TOP, SOUTH, picture);

    // the machine
    op1f_paint_box(canvas, mx - 1, my - 2, 126, 1, GREY);
    op1f_paint_box(canvas, mx - 1, my + 84, 126, 1, GREY);
    op1f_paint_box(canvas, mx - 1, my - 2, 1, 87, GREY);
    op1f_paint_box(canvas, mx + 124, my - 2, 1, 87, GREY);
    spool(canvas, mx + 32, my + 34, 150, turn, tape, dark);
    spool(canvas, mx + 92, my + 34, 256, turn, tape, dark);
    op1f_paint_box(canvas, mx + 24, my + 64, 76, 12, BLACK);
    for (int i = 0; i < 9; ++i) op1f_paint_box(canvas, mx + 29 + i * 7, my + 67, 5, 6, i * 28 < kick ? (i > 6 ? RED : LIGHT) : DIM);

    const int run = (int)((page.run.at >> 15) & 0xffffu);
    strand.paint(canvas, 0, split, tape);
    strand.running(canvas, 0, split, run, dark, sound, sounds);
    body(canvas, cx - 6 * UNIT, FLOOR - 10 * UNIT - off_ground, UNIT, pose);
    strand.paint(canvas, split, strand.count - 1, tape);
    strand.running(canvas, split, strand.count - 1, run, dark, sound, sounds);

    // the two heads: red as a sound goes on, white as its repeat comes off
    for (int e = 0; e < 2; ++e) {
        const int y = e ? in_y : out_y, on = e ? repeat : since < 150u ? 256 : 0;
        op1f_paint_box(canvas, slot - 5, y - 9, 10, 18, BLACK);
        op1f_paint_box(canvas, slot - 4, y - 8, 8, 16, on > 30 ? (e ? scene::grey(on < 128 ? 128 : on) : RED) : GREY);
        if (on > 30)
            for (int i = -2; i <= 2; ++i) op1f_paint_box(canvas, slot + 9 + ((256 - on) >> 4) + 2 * (2 - scene::size(i)), y + i * 6, 2, 2, scene::grey(on));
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
