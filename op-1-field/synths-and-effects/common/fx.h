// What the three effect packs (sync delay, tape echo, spew) share on the OP-1 Field (MIT, this repository): the
// unit's audio to and from fxcore.h's, mixing, what a page is told of the sound, and the small Clawds the pages draw.
#pragma once
#include "clawd.h"
#include "fxcore.h"

#ifndef OP1F_HOST
extern "C" int op1f_tape_now(Op1fTapeNow* now) OP1F_NAMED("op1f_tape_now") __attribute__((weak));
#endif

namespace fx {
typedef unsigned u32;
enum { FRAMES = 64, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, UNITY = 65536 };

// a + b, held at full scale.
inline int add(int a, int b) {
    const u32 s = (u32)a + (u32)b;
    const u32 over = 0u - ((~((u32)a ^ (u32)b) & ((u32)a ^ s)) >> 31);
    return (int)((s & ~over) | ((((u32)a >> 31) + 0x7fffffffu) & over));
}
// x times g / 65536, g from 0 to 65536, rounded toward 0.
inline int scaled(int x, u32 g) {
    const u32 sign = 0u - ((u32)x >> 31), m = ((u32)x ^ sign) - sign;
    const u32 p = (m >> 16) * g + (((m & 0xffffu) * g) >> 16);
    return (int)((p ^ sign) - sign);
}
inline int held(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
// 0 to 100 as a gain in 65536ths, and in Q15 (100 is 65536, and 32768).
inline u32 gain(int hundredths) { return ((u32)hundredths * 167772u + 128u) >> 8; }
inline int q15(int hundredths) { return (int)(((u32)hundredths * 83886u + 128u) >> 8); }
// The block's `period` (a 96th of a beat in frames times 2^18) as fxcore's tick: frames times 256.
inline u32 tick_q8(u32 period) { return period >> 10; }

// The block's two sides as fxcore's Q15, in the pack's own scratch (one audio thread: never two blocks at once).
struct Scratch { int left[FRAMES], right[FRAMES]; short level[FRAMES]; };
inline u32 take(Scratch& s, const int* left, const int* right, u32 frames) {
    u32 loud = 0;
    for (u32 i = 0; i < frames; ++i) {
        const int l = left[i] >> 16, r = right[i] >> 16;
        s.left[i] = l;
        s.right[i] = r;
        loud |= (u32)(l < 0 ? -l : l) | (u32)(r < 0 ? -r : r);
    }
    return loud;                                          // no smaller than the loudest sample, and under twice it
}

// ---------------------------------------------------------------- the four sends, on shift
//
// How much of each of tape tracks 1 to 4 goes into the effect, 0 to 100, when the effect is the master's: the pack's
// four "more values" (open-field's base 65), turned with shift and the knobs. All at 100 the effect hears the whole
// mix, bit for bit as without them. Below 100 the rest of that track is taken out of what the effect hears; the track
// itself plays on as loud as before, and so does everything that is not on the tape.
//
// The firmware keeps each track's own sound of the block, 64 frames left and then 64 right in Q31, after its level and
// pan (0x8f01e3ec(track) answers where), adds the four, and passes the sum through the tape's gentle filter and its
// fade before the master effect hears it. So what is taken out here passes the same filter and fade first. All of it
// is only read, nothing of the firmware is changed: the addresses are OS 1.7.3's, as open-field-packs' `insert`
// (booboono1) and `8 tracks` (Faust), both MIT, found and use them. Tracks 5 to 8 of `8 tracks` are not among the four.
// On a sound's own effect, or on a wagon of fx train, there is no tape to take from and the sends do nothing.
enum { SENDS = 4, SEND_MOST = 100, SEND_STEP = 2 };
#ifdef OP1F_HOST
static int host_track[SENDS][2 * FRAMES], host_tape_filter = 0x7fffffff, host_tape_fade = 0x7fffffff;
static u32 host_tape_flags = 0;
inline const int* track_sound(u32 t) { return host_track[t]; }
inline int tape_filter() { return host_tape_filter; }
inline int tape_fade() { return host_tape_fade; }
inline bool tape_moves() { return (host_tape_flags & (u32)OP1F_TAPE_MOVES) != 0; }
#else
inline const int* track_sound(u32 t) { return ((const int* (*)(int))0x8f01e3ecu)((int)t); }
inline int tape_filter() { return ((const volatile int*)0x119047f4u)[128]; }      // its factor up to twice the tape's speed
inline int tape_fade() { return *(const volatile int*)0x84c62310u; }
inline bool tape_moves() {
    if (&op1f_tape_now == 0) return false;                // a base before 71
    Op1fTapeNow now;
    now.bytes = sizeof now;
    return op1f_tape_now(&now) == 0 && (now.flags & (u32)OP1F_TAPE_MOVES) != 0;
}
#endif

struct Sends {
    int cut[SENDS];               // how much of each track is taken out now, 0 to 128 times 256: it glides to what is asked
    int was[2];                   // the tape filter's state, left and right, Q27
};
// Takes what the sends hold back out of the scratch, which take() has just filled from left and right.
inline void hold_back(Sends& s, Scratch& scratch, const Op1fEffectBlock* now, u32 frames, bool fresh) {
    if (now->place != (u32)OP1F_PLACE_MASTER) return;
    unsigned count = 0;
    const int* more = op1f_more_of_effect(now, &count);
    u32 any = 0;
    for (u32 t = 0; t < (u32)SENDS; ++t) {
        const int send = more != 0 && t < count ? held(more[t], 0, SEND_MOST) : (int)SEND_MOST;
        const int want = ((SEND_MOST - send) * 83886 + 128) >> 8;          // 0 to 32768: 128 times 256
        int step = (want - s.cut[t]) >> 3;
        if (step == 0) step = (want > s.cut[t]) - (want < s.cut[t]);
        s.cut[t] = fresh ? want : s.cut[t] + step;
        any |= (u32)s.cut[t];
    }
    if (any < 256u || !tape_moves()) { s.was[0] = s.was[1] = 0; return; }
    const int* track[SENDS];
    int cut[SENDS];
    u32 used = 0;
    for (u32 t = 0; t < (u32)SENDS; ++t) {
        const int c = s.cut[t] >> 8;
        if (c == 0) continue;
        track[used] = track_sound(t);
        cut[used++] = c;
    }
    const u32 factor = ((u32)tape_filter() + 0x4000u) >> 15, fade = ((u32)tape_fade() + 0x4000u) >> 15;
    for (u32 side = 0; side < 2u; ++side) {
        const int* in = side ? now->right : now->left;
        int* out = side ? scratch.right : scratch.left;
        int y = s.was[side];
        for (u32 i = 0; i < frames; ++i) {
            int x = 0;                                                     // Q27: four tracks at full scale, and twice that
            for (u32 k = 0; k < used; ++k) x += (track[k][side * (u32)FRAMES + i] >> 11) * cut[k];
            y += scaled(x - y, factor);
            const int heard = ((in[i] >> 4) - (fade >= (u32)UNITY ? y : scaled(y, fade))) >> 12;
            out[i] = heard > 32767 ? 32767 : heard < -32768 ? -32768 : heard;
        }
        s.was[side] = y;
    }
}

// Shift and a knob on the effect's own page: the turns are noted on the keys' thread and set on the display's.
struct Turns {
    volatile int turned[SENDS];   // what the keys' thread has counted, 1024 a detent
    int done[SENDS];              // what the page has used of it
    int note(const Op1fInput* e) {
        if (e->what != (u32)OP1F_TURN || !e->mine || !e->shift || e->key >= (u32)SENDS) return 0;
        turned[e->key] = turned[e->key] + e->turn;
        return 1;
    }
    void apply(const Op1fCard* card, u32 ask, u32 where) {
        for (u32 t = 0; t < (u32)SENDS; ++t) {
            const int left = turned[t] - done[t], detents = left / 1024;
            if (detents == 0) continue;
            done[t] += detents * 1024;
            int send = SEND_MOST;
            if (op1f_more_get(card, ask, where, t, &send) != 0) continue;
            op1f_more_set(card, ask, where, t, held(send + detents * SEND_STEP, 0, SEND_MOST));
        }
    }
};
// The four slots while shift is held: a send each. Where there is no tape in what the effect hears, they say so.
inline void send_slots(void* canvas, const Op1fCard* card, u32 ask, u32 where) {
    static const char* const TRACK[SENDS] = {"track 1", "track 2", "track 3", "track 4"};
    for (u32 t = 0; t < (u32)SENDS; ++t) {
        int send = SEND_MOST;
        op1f_more_heard(card, ask, where, t, &send);
        send = held(send, 0, SEND_MOST);
        screen::Text s;
        if (where == (u32)OP1F_PLACE_MASTER) s.put(send).put("%");
        else s.put("master");
        clawd::slot(canvas, t, TRACK[t], where == (u32)OP1F_PLACE_MASTER ? (int)clawd::udiv((u32)send << 10, 100u) : 0, s.s);
    }
}

// What the page is told of the sound, by the place whose page is up: single words the audio thread writes.
struct Seen {
    volatile u32 where, how;      // shown()'s
    volatile u32 loud;            // the loudest input since the page last looked, Q15
    volatile u32 time, steps, held, period;
};

// The page's ear: when did a sound start? The last six starts, in the frame's ms.
struct Ear {
    enum { STARTS = 6 };
    u32 at[STARTS], next, slow, last, level;
    void listen(Seen& seen, u32 ms) {
        const u32 loud = seen.loud;
        seen.loud = 0;
        level = loud;
        if (loud > 1200u && loud > slow * 2u && ms - last > 100u) {
            at[next] = ms;
            next = next + 1u == (u32)STARTS ? 0u : next + 1u;
            last = ms;
        }
        slow = loud > slow ? loud : slow - (slow >> 3);
    }
    // ms since the latest start, or a long while.
    u32 since(u32 ms) const { return last ? ms - last : 60000u; }
};

// A small Clawd in one flat colour, `s` pixels a unit: an echo of the big one. (x, y) is the body's top left.
inline void small(void* canvas, int x, int y, int s, unsigned colour, int up) {
    static const signed char LEG[4] = {1, 3, 8, 10};
    op1f_paint_box(canvas, x, y - up, 12 * s, 8 * s, colour);
    op1f_paint_box(canvas, x - 2 * s, y - up + (up ? 2 : 4) * s, 2 * s, 2 * s, colour);
    op1f_paint_box(canvas, x + 12 * s, y - up + (up ? 2 : 4) * s, 2 * s, 2 * s, colour);
    for (int i = 0; i < 4; ++i) op1f_paint_box(canvas, x + LEG[i] * s, y - up + 8 * s, s, 2 * s, colour);
    op1f_paint_box(canvas, x + 2 * s, y - up + 2 * s, s, 2 * s, clawd::BLACK);
    op1f_paint_box(canvas, x + 9 * s, y - up + 2 * s, s, 2 * s, clawd::BLACK);
}

// A block's `period` as ms for `ticks` 96ths of a beat (for the page's own clock): frames x 2^18 -> ms.
inline u32 ticks_ms(u32 period, u32 ticks) {
    const u32 frames = ((period >> 6) * ticks) >> 12;
    return (frames * 743u) >> 15;                         // 1000 / 44100
}
}
