/* What the three effect plugins (sync delay, tape echo, spew) share on the original OP-1: the tempo as fxcore.h
 * wants it, mixing, what a screen is told of the sound, and the small Clawds the screens draw.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#ifndef FX_H
#define FX_H
#include "clawd.h"
#include "fxcore.h"

#define FX_SCRATCH_SAMPLES (OP1_FX_SCRATCH_BYTES / 2)     /* 88230 16-bit samples a position: 2.0 s */

/* The OP-1's tempo as fxcore's tick (1/96 of a beat in frames, times 256), and the beat clock read with it.
 * Without a clock yet: 120 bpm. Once a block, never per sample (it divides). */
#ifdef OP1_HOST
__attribute__((weak)) op1_beat_t fx_host_beat;            /* the clock the tests set (the SDK's own is one per file) */
#define op1_beat_clock(b) ((void)(*(b) = fx_host_beat))
#endif
static inline unsigned fx_tick_q8(op1_beat_t *c)
{
    op1_beat_clock(c);
    if (c->len <= 0) return 58800u;
    return (unsigned)(c->len / 96) >> 6;
}
/* dry + (wet - dry) x mix, mix Q15 */
static inline int16_t fx_mix(int dry, int wet, int mix) { return op1_sat16(dry + ((wet - dry) * mix) / 32768); }
/* a time list knob: which of n entries */
static inline int fx_list(const int16_t *p, int k, int n)
{
    int i = op1_fx_list(op1_fx_param_q15(p, k), n);
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}

/* ---- the four sends, on Shift ----
 * How much of each of tape tracks 1 to 4 goes into the effect, 0 .. 100 %, 2 % a click, when the effect is the
 * master's: Shift + the four knobs (op1r's Shift words, saved with the master's settings). All at 100 the effect hears
 * the whole mix, exactly as without them. Below 100 the rest of that track is taken out of what the effect hears; the
 * track itself plays on as loud as before, and so does everything that is not on the tape.
 * The master effect is handed the finished mix, so the track's own sound is asked of op1r (op1_sc_source: this block,
 * before the fader; 5 .. 7 % CPU while a send is under 100) and given the mixer's level and pan as the mix has them
 * (the words screens/fxroute.c reads; nothing is written). On the synth and drum effects there is no tape to take
 * from and the sends do nothing. With op1r's FX2 SOURCE on INSTRUMENT or AUX the effect does not hear the master
 * mix, so it has to stand on MASTER, which it does out of the box. */
enum { FX_SENDS = 4, FX_SEND_STEPS = 51 };
#ifdef OP1_HOST
__attribute__((weak)) int16_t fx_host_track[FX_SENDS][OP1_FX_BLOCK];     /* the tracks' sound, for the tests */
__attribute__((weak)) int fx_host_tracks, fx_host_pos;                   /* 1: there is a tape; the screen's position */
__attribute__((weak)) int16_t fx_host_vol[FX_SENDS] = { 32767, 32767, 32767, 32767 }, fx_host_lev[FX_SENDS] = { 32767, 32767, 32767, 32767 },
                              fx_host_mute[FX_SENDS] = { 32767, 32767, 32767, 32767 }, fx_host_pan[FX_SENDS] = { 1, 1, 1, 1 };
#define FX_T_VOL  fx_host_vol
#define FX_T_LEV  fx_host_lev
#define FX_T_MUTE fx_host_mute
#define FX_T_PAN  fx_host_pan
static inline int fx_track(int t, int16_t *out)
{
    for (int i = 0; i < OP1_FX_BLOCK; i++) out[i] = fx_host_tracks ? fx_host_track[t][i] : 0;
    return fx_host_tracks;
}
static inline int fx_screen_pos(void) { return fx_host_pos; }
#else
#define FX_T_VOL  ((const volatile int16_t *)0xFF801928)
#define FX_T_LEV  ((const volatile int16_t *)0xFF8018B4)
#define FX_T_MUTE ((const volatile int16_t *)0xFF8018C4)
#define FX_T_PAN  ((const volatile int16_t *)0xFF801930)
static inline int fx_track(int t, int16_t *out) { return op1_sc_source(OP1_SC_T1 + t, out); }
static inline int fx_screen_pos(void) { return op1_fx_screen_pos() % 3; }
#endif

/* from the effect's init and its screen's, as op1r wants it */
static inline void fx_sends_register(const op1_fx_t *fx)
{
    for (int k = 0; k < FX_SENDS; k++) op1_fx_shift_ext(fx, k, FX_SEND_STEPS, (101 * 32768) / 102);
}
/* send t in per cent. A word of 0 is none of the 51 steps' (the lowest is 321): not set yet, so all of it */
static inline int fx_send(const int16_t *w, int t) { return w[t] <= 0 ? 100 : 2 * ((w[t] * FX_SEND_STEPS) >> 15); }
static inline int fx_q15(int a, int b) { return (a * b) >> 15; }

typedef struct { int32_t cut[FX_SENDS]; } fx_sends;         /* how much of each track is taken out now, Q15: it glides */

/* Takes what the sends hold back out of a and b, the effect's input (16-bit samples in ints). */
static inline void fx_hold_back(fx_sends *s, int pos, int *a, int *b)
{
    int32_t e[OP1_FX_BLOCK], f[OP1_FX_BLOCK];
    int16_t track[OP1_FX_BLOCK];
    int any = 0;
    if (pos != OP1_FX_MASTER) return;
    const int16_t *w = op1_fx_shift_words(pos);
    for (int t = 0; t < FX_SENDS; t++) {
        const int want = ((100 - fx_send(w, t)) * 5243) >> 4;                 /* 0 .. 32768 */
        int step = (want - s->cut[t]) >> 3;
        if (step == 0) step = (want > s->cut[t]) - (want < s->cut[t]);
        s->cut[t] += step;
        if (s->cut[t] == 0 || !fx_track(t, track)) continue;
        if (!any) for (int i = 0; i < OP1_FX_BLOCK; i++) e[i] = f[i] = 0;
        any = 1;
        const int pan = FX_T_PAN[t], left = 2 * (0x4000 - pan), right = 2 * (pan + 0x4000);
        const int level = fx_q15(fx_q15(fx_q15(FX_T_VOL[t], FX_T_LEV[t]), FX_T_MUTE[t]), s->cut[t]);
        const int gl = fx_q15(level, left < 0 ? 0 : left > 32767 ? 32767 : left);
        const int gr = fx_q15(level, right < 0 ? 0 : right > 32767 ? 32767 : right);
        for (int i = 0; i < OP1_FX_BLOCK; i++) { e[i] += (track[i] * gl) >> 13; f[i] += (track[i] * gr) >> 13; }
    }
    if (!any) return;
    for (int i = 0; i < OP1_FX_BLOCK; i++) { a[i] = op1_sat16(a[i] - ((e[i] + 2) >> 2)); b[i] = op1_sat16(b[i] - ((f[i] + 2) >> 2)); }
}

/* the title and the four slots: the knobs, or the sends while Shift is held */
static inline void fx_frame_draw(void *r, int pos, const char *name, const char *tag,
                                 const char *const lab[4], const char val[4][16], const int16_t fill[4])
{
    static const char *const track[FX_SENDS] = { "track 1", "track 2", "track 3", "track 4" };
    char send[4][16];
    int16_t full[4];
    if (!op1_shift_held()) { cw_frame_draw(r, name, tag, lab, val, fill); return; }
    const int16_t *w = op1_fx_shift_words(pos);
    for (int t = 0; t < FX_SENDS; t++) {
        const int s = fx_send(w, t);
        full[t] = (int16_t)(pos == OP1_FX_MASTER ? s * 32767 / 100 : 0);
        if (pos == OP1_FX_MASTER) cw_pct(send[t], full[t]); else cw_put(send[t], "master");
    }
    cw_frame_draw(r, name, "shift", track, (const char (*)[16])send, full);
}

/* What a screen is told of the sound, a set a position: single words the audio interrupt writes. */
typedef struct { volatile uint32_t loud, tick, time, steps, held; } fx_seen;
static inline void fx_hear(fx_seen *s, const int16_t *a, const int16_t *b)
{
    uint32_t loud = 0;
    for (int i = 0; i < OP1_FX_BLOCK; i++) {
        loud |= (uint32_t)(a[i] < 0 ? -a[i] : a[i]);
        if (b) loud |= (uint32_t)(b[i] < 0 ? -b[i] : b[i]);
    }
    if (loud > s->loud) s->loud = loud;
}
/* The screen's ear: when did a sound start? The last six starts, in the screen's own ms. */
#define FX_STARTS 6
typedef struct { uint32_t at[FX_STARTS], next, slow, last, ms; } fx_ear;
static inline void fx_listen(fx_ear *e, fx_seen *s, int dt)
{
    e->ms += (uint32_t)(dt > 0 && dt < 500 ? dt : 16);
    if (!e->ms) e->ms = 1;
    const uint32_t loud = s->loud;
    s->loud = 0;
    if (loud > 1200u && loud > e->slow * 2u && e->ms - e->last > 100u) {
        e->at[e->next] = e->ms;
        e->next = (e->next + 1u) % FX_STARTS;
        e->last = e->ms;
    }
    e->slow = loud > e->slow ? loud : e->slow - (e->slow >> 3);
}
static inline uint32_t fx_since(const fx_ear *e) { return e->last ? e->ms - e->last : 60000u; }
/* `ticks` 96ths of a beat in ms */
static inline uint32_t fx_ticks_ms(uint32_t tick_q8, uint32_t ticks)
{
    const uint32_t ms = ((tick_q8 ? tick_q8 : 58800u) * ticks >> 8) * 10u / 441u;
    return ms ? ms : 1u;
}
/* A small Clawd in one flat colour, `s` pixels a unit: an echo of the big one. */
static inline void fx_small(void *r, int x, int y, int s, const uint8_t *c, int up)
{
    static const int8_t leg[4] = { 1, 3, 8, 10 };
    y -= up;
    cw_box(r, x, y, 12 * s, 8 * s, c);
    cw_box(r, x - 2 * s, y + (up ? 2 : 4) * s, 2 * s, 2 * s, c);
    cw_box(r, x + 12 * s, y + (up ? 2 : 4) * s, 2 * s, 2 * s, c);
    for (int i = 0; i < 4; i++) cw_box(r, x + leg[i] * s, y + 8 * s, s, 2 * s, c);
    cw_box(r, x + 2 * s, y + 2 * s, s, 2 * s, CW_BLACK);
    cw_box(r, x + 9 * s, y + 2 * s, s, 2 * s, CW_BLACK);
}
/* the floor every effect screen stands on */
static inline void fx_floor(void *r)
{
    for (int x = 4; x < 312; x += 8) { cw_box(r, x, 100, 1, 1, CW_DIM); cw_box(r, x + 4, 104, 2, 1, CW_GREY); }
}
/* ---- scenery for the delays' pages: halftone dots of one to six pixels in four greys on a staggered 8-pixel grid,
 * and the greys that go with how loud a repeat still is (0 .. 256) ---- */
enum { FX_TINT = 0x1000 };                                  /* added to a dot's strength: in Clawd's colour */
static const uint8_t FX_LIGHT[4] = { 0xCD, 0xD0, 0xC2, 0xFF };
static inline int fx_held(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
static inline int fx_size(int v) { return v < 0 ? -v : v; }
static inline int fx_far(int x, int y)                      /* about how far (x, y) is from (0, 0): within 7 % */
{
    x = fx_size(x); y = fx_size(y);
    return x > y ? x + y * 3 / 8 : y + x * 3 / 8;
}
static inline const uint8_t *fx_grey(int v) { return v > 200 ? CW_WHITE : v > 120 ? FX_LIGHT : v > 50 ? CW_GREY : CW_DIM; }
static inline void fx_dots(void *r, int x0, int x1, int y0, int y1, void (*row)(int y), int (*dot)(int x))
{
    int odd = 0;
    for (int y = y0; y + 6 <= y1; y += 8, odd ^= 4) {
        row(y + 3);
        for (int x = x0 + odd; x + 6 <= x1; x += 8) {
            int v = dot(x + 3);
            const int tint = v & FX_TINT;
            v &= FX_TINT - 1;
            if (v < 44) continue;
            const int z = v > 225 ? 6 : v > 180 ? 5 : v > 135 ? 4 : v > 90 ? 3 : v > 52 ? 2 : 1, in = (6 - z) / 2;
            cw_box(r, x + in, y + in, z, z, tint ? CW_CLAWD : v > 200 ? FX_LIGHT : v > 84 ? CW_GREY : CW_DIM);
        }
    }
}
/* e^(-age / tau), 0 .. 256 */
static inline int fx_fade(uint32_t age, uint32_t tau)
{
    if (age > 4000u) return 0;
    const uint32_t x = age * 369u / tau, whole = x >> 8;
    return whole > 8u ? 0 : (int)((256u - ((x & 255u) >> 1)) >> whole);
}
/* a sine -256 .. 256 of an angle in 8192ths of a turn; one that turns `ms` a radian */
static inline int fx_sin(int32_t a) { return op1_sin(a & 8191) / 128; }
static inline int32_t fx_turn(uint32_t ms, uint32_t a_radian) { return (int32_t)((ms % (a_radian * 1000u)) * 1304u / a_radian & 8191u); }
#endif
