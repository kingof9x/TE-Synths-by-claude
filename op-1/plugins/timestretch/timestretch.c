/* "clawd stretch" for the original OP-1 (op1r plugin): plays the slot's sampler recording (up to 6 s) as a loop that
 * follows the OP-1's tempo, either like a tape (faster is higher) or timestretched (the tempo changes the speed, the
 * key changes the pitch, each on its own).
 *   blue   start of the loop in the recording            Shift + turn: play   loop / once
 *   green  end of the loop                               Shift + turn: reverse  off / on
 *   white  pitch, -24 .. +24 semitones                   Shift + turn: mode   repitch / stretch
 *   red    the recording's own tempo, 40 .. 240 bpm      press: the sample browser (the sampler's presets)
 * The loop plays at (OP-1 tempo / the recording's tempo) times its recorded speed. The A key plays the recording at
 * its own pitch, as the OP-1's sampler does; other keys transpose it.
 * Stretch mode is two overlapping grains of 46 ms with raised-cosine windows that follow a play position moving at
 * the stretched speed; each grain reads the recording at the note's pitch. Repitch mode is one read head.
 * Record the sample with the stock sampler engine on the same slot (then choose this engine), or load one with a
 * press of the red knob.
 * The OP-1 Field version is op-1-field/synths-and-effects (timestretch, after OP-XY Timestretch); this is a new build for
 * op1r's rules, not that code.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"

typedef struct { uint32_t vtable; uint16_t tag; } ts_voice;
#define TS_TAG 0x7153
#define TS_ROOT_INC 21425558u       /* the A above middle C at the voice rate: the recording's own pitch */
#define TS_GRAIN_STEP (1u << 20)    /* window phase per sample: a grain is 4096 samples at 88.2 kHz */
#define TS_MIN_SPAN 1024

typedef struct {
    int32_t  pi; uint32_t pf;       /* play position in the recording: sample and 16-bit fraction */
    int32_t  gi[2]; uint32_t gf[2]; /* the two grains' read positions */
    uint32_t wph;                   /* window phase of grain 0 (grain 1 is half a window on) */
    uint8_t  fresh, on, ending, done0, done1;
} ts_state;
static ts_state ts_s[OP1_VOICES];
static volatile int32_t ts_len;     /* the recording's length in samples (0: none) */
volatile int32_t ts_pos;            /* the newest voice's play position (screen) */
volatile uint8_t ts_playing;
#ifdef OP1_HOST
int32_t ts_host_beat_len;       /* host tests set the OP-1's beat length here (the harness clock is per source file) */
#endif

static int32_t ts_recorded_length(const uint8_t *sb)
{
    if (!sb) return 0;
    const int16_t *p = op1_sample_peaks(sb);
    for (int i = OP1_PEAK_BUCKETS - 1; i >= 0; i--)
        if (p[i] > 96) { int32_t n = (i + 1) * 256; return n > OP1_SAMPLE_MAX ? OP1_SAMPLE_MAX : n; }
    return 0;
}
/* 2^(x / 4096), x -8192 .. 8192, Q12 */
static int32_t ts_pow2(int32_t x)
{
    int32_t o = 4096;
    while (x >= 4096) { o <<= 1; x -= 4096; }
    while (x < 0) { o >>= 1; x += 4096; }
    return (o * (4096 + ((x * (2692 + ((x * 1404) >> 12))) >> 12))) >> 12;
}
static inline int ts_semis(int16_t k) { int32_t d = (cw_k(k) - 16384) * 24; return (int)((d + (d >= 0 ? 8192 : -8192)) / 16384); }
static inline int ts_bpm(int16_t k) { return 40 + ((cw_k(k) * 200 + 16383) >> 15); }
static inline int ts_once(const int16_t *p) { return p[5] > 16384; }
static inline int ts_reverse(const int16_t *p) { return p[6] > 16384; }
static inline int ts_stretch(const int16_t *p) { return p[7] <= 0 || p[7] > 16384; }   /* an unset word: stretch */
/* the loop [a, b) in samples */
static void ts_region(const int16_t *p, int32_t len, int32_t *a, int32_t *b)
{
    int32_t s = (int32_t)(((int64_t)cw_k(p[0]) * len) >> 15), e = (int32_t)(((int64_t)cw_k(p[1]) * len) >> 15);
    if (e < s) { int32_t t = s; s = e; e = t; }
    if (e - s < TS_MIN_SPAN) { e = s + TS_MIN_SPAN; if (e > len) { e = len; s = e - TS_MIN_SPAN; } }
    if (s < 0) s = 0;
    *a = s; *b = e;
}

static void ts_note_on(void *self, const int16_t *params)
{
    ts_voice *v = (ts_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    (void)params;
    if (vi >= OP1_VOICES) return;
    v->tag = 0;
    ts_len = ts_recorded_length(op1_sample_buffer(op1_current_slot()));
    ts_s[vi].fresh = 1; ts_s[vi].on = 1;
    v->tag = TS_TAG;
}

static inline int32_t ts_read(const int16_t *d, int32_t i, uint32_t f, int32_t len)
{
    if (i < 0) i = 0;
    if (i > len - 2) i = len - 2;
    return d[i] + ((((int32_t)d[i + 1] - d[i]) * (int32_t)(f >> 1)) >> 15);
}

/* three times the recording's level (9.5 dB): straight to 0.6 of full scale, then a soft bend to 0.96 */
static inline int32_t ts_louder(int32_t x)
{
    x *= 3;
    int32_t m = x < 0 ? -x : x;
    if (m <= 19661) return x;
    int32_t d = m - 19661;
    if (d > 22937) d = 22937;
    m = 19661 + d - ((d * d) >> 16) - ((d * d) >> 18) - ((d * d) >> 19);
    return x < 0 ? -m : m;
}

static void ts_render(void *self, int16_t *out, const int16_t *params)
{
    ts_voice *v = (ts_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    const uint8_t *sb = op1_sample_buffer(op1_current_slot());
    int32_t len = ts_len;
    if (v->tag != TS_TAG || vi >= OP1_VOICES || !ts_s[vi].on || !sb || len < TS_MIN_SPAN * 2) {
        for (int n = 0; n < OP1_BLOCK; n++) out[n] = 0;
        return;
    }
    ts_state *s = &ts_s[vi];
    const int16_t *d = op1_sample_data(sb);
    const int16_t *sine = op1_sin_tab();
    int32_t a, b;
    ts_region(params, len, &a, &b);
    const int rev = ts_reverse(params), once = ts_once(params), stretch = ts_stretch(params);
    /* speeds, as 16.16 recording samples per voice sample: the note (and the pitch knob), and the tempo ratio */
    uint32_t inc = (uint32_t)OP1_PITCH_INC[0];
    if (inc > (1u << 28)) inc = 1u << 28;
    uint32_t note = (uint32_t)(((uint64_t)inc << 15) / TS_ROOT_INC);                 /* 32768 = the recording's pitch */
    note = (uint32_t)(((uint64_t)note * (uint32_t)ts_pow2(ts_semis(params[2]) * 4096 / 12)) >> 12);
    if (note > (8u << 16)) note = 8u << 16;
    op1_beat_t bc;
    op1_beat_clock(&bc);
#ifdef OP1_HOST
    if (ts_host_beat_len) bc.len = ts_host_beat_len;
#endif
    uint32_t ratio = 4096;                                                           /* OP-1 tempo / recording tempo, Q12 */
    if (bc.len > 0) {
        uint32_t bpm10 = (uint32_t)(((uint64_t)2646000 * 16384 * 10) / (uint32_t)bc.len);
        ratio = bpm10 * 4096u / (uint32_t)(ts_bpm(params[3]) * 10);
        if (ratio < 512) ratio = 512;
        if (ratio > 32768) ratio = 32768;
    }
    const uint32_t pstep = stretch ? (32768u * ratio) >> 12 : (uint32_t)(((uint64_t)note * ratio) >> 12);
    const int32_t gain = op1_voice_vel_gain(self);

    if (s->fresh) {
        s->fresh = 0;
        s->pi = rev ? b - 1 : a; s->pf = 0;
        s->gi[0] = s->gi[1] = s->pi; s->gf[0] = s->gf[1] = 0;
        s->wph = 0; s->ending = 0; s->done0 = 0; s->done1 = 1;                      /* grain 1 comes in half a window on */
    }
    int32_t pi = s->pi; uint32_t pf = s->pf;
    if (stretch) {
        int32_t g0 = s->gi[0], g1 = s->gi[1]; uint32_t f0 = s->gf[0], f1 = s->gf[1], wph = s->wph;
        for (int n = 0; n < OP1_BLOCK; n++) {
            /* the play position */
            pf += pstep;
            if (rev) { pi -= (int32_t)(pf >> 16); if (pi < a) { if (once) s->ending = 1; else pi += b - a; } }
            else     { pi += (int32_t)(pf >> 16); if (pi >= b) { if (once) s->ending = 1; else pi -= b - a; } }
            pf &= 0xFFFFu;
            /* windows: a grain starts again from the play position each time its window closes */
            uint32_t w1 = wph + TS_GRAIN_STEP;
            if (w1 < wph) { if (s->ending) s->done0 = 1; else { g0 = pi; f0 = pf; s->done0 = 0; } }
            if ((w1 ^ wph) & 0x80000000u && !(w1 < wph)) { if (s->ending) s->done1 = 1; else { g1 = pi; f1 = pf; s->done1 = 0; } }
            wph = w1;
            int32_t c = sine[((wph >> 19) + 2048) & 8191] >> 1;                       /* cos / 2 */
            int32_t x = 0;
            if (!s->done0) x += ts_read(d, g0, f0, len) * (16384 - c) >> 15;
            if (!s->done1) x += ts_read(d, g1, f1, len) * (16384 + c) >> 15;
            f0 += note; f1 += note;
            if (rev) { g0 -= (int32_t)(f0 >> 16); g1 -= (int32_t)(f1 >> 16); }
            else     { g0 += (int32_t)(f0 >> 16); g1 += (int32_t)(f1 >> 16); }
            f0 &= 0xFFFFu; f1 &= 0xFFFFu;
            out[n] = (int16_t)ts_louder((x * gain) >> 15);
        }
        s->gi[0] = g0; s->gi[1] = g1; s->gf[0] = f0; s->gf[1] = f1; s->wph = wph;
        if (s->ending && s->done0 && s->done1) s->on = 0;
    } else {
        for (int n = 0; n < OP1_BLOCK; n++) {
            int32_t e = pi - a < b - 1 - pi ? pi - a : b - 1 - pi;                    /* a 64-sample fade at the loop's ends */
            e = e < 0 ? 0 : e > 64 ? 64 : e;
            int32_t x = s->ending ? 0 : (ts_read(d, pi, pf, len) * e) >> 6;
            pf += pstep;
            if (rev) { pi -= (int32_t)(pf >> 16); if (pi < a) { if (once) s->ending = 1; else pi += b - a; } }
            else     { pi += (int32_t)(pf >> 16); if (pi >= b) { if (once) s->ending = 1; else pi -= b - a; } }
            pf &= 0xFFFFu;
            out[n] = (int16_t)ts_louder((x * gain) >> 15);
        }
        if (s->ending) s->on = 0;
    }
    if (pi < a) pi = a;
    if (pi >= b) pi = b - 1;
    s->pi = pi; s->pf = pf;
    ts_pos = pi; ts_playing = s->on;
}

const op1_engine_t ENGINE_timestretch = { ts_note_on, ts_render, 0,
                                          { OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_BROWSE } };

/* ======================= screen (GUI thread) =======================
 * The recording itself, across the top: one pixel column per 1/288 of it, drawn from the lowest to the highest
 * sample in that column's span, so no peak is missed. Nothing is drawn over it but the red play line. The part
 * outside the loop is dim, the part already played is white. Clawd stands below and holds the two markers apart
 * (blue: start, green: end), wider in stretch mode as the loop is longer, bigger or smaller with the pitch in
 * repitch mode. */
#define TS_COLS 288
static uint32_t ts_t;
static int8_t ts_lo[TS_COLS], ts_hi[TS_COLS];     /* per column, in 1/128 of full level */
static int32_t ts_pic_len, ts_pic_sum;             /* what the picture was made from */
static int ts_pic_next = TS_COLS;                  /* the next column to work out (TS_COLS: done) */

static void ts_screen_init(void *scr) { (void)scr; }
static int ts_floor(int x, int y) { (void)x; return y > 101 ? 2 : 1; }

static void ts_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "start", "end", "pitch", "tempo" };
    static const char *const lab2[4] = { "play", "reverse", "mode", "tempo" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4], wsh[8];
    op1_synth_knobs_live(slot, k);
    const int16_t *w = op1_knobs_shown(0, 0, op1_synth_knobs(slot), wsh);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    const uint8_t *sb = op1_sample_buffer(slot);
    if (ts_t++ % 30 == 0) {                                             /* twice a second: has the recording changed? */
        int32_t len = ts_recorded_length(sb);
        uint32_t sum = 0;
        const int16_t *pk = sb ? op1_sample_peaks(sb) : 0;
        for (int i = 0; pk && i < OP1_PEAK_BUCKETS; i++) sum = sum * 31u + (uint16_t)pk[i];
        if (len != ts_pic_len || (int32_t)sum != ts_pic_sum) { ts_pic_len = len; ts_pic_sum = (int32_t)sum; ts_pic_next = 0; }
    }
    int32_t len = sb ? ts_pic_len : 0;
    for (int n = 0; n < 36 && ts_pic_next < TS_COLS; n++, ts_pic_next++) {   /* the picture, a few columns a frame */
        int c = ts_pic_next, lo = 0, hi = 0;
        if (len >= TS_MIN_SPAN * 2) {
            const int16_t *d = op1_sample_data(sb);
            int32_t i0 = (int32_t)((int64_t)c * len / TS_COLS), i1 = (int32_t)((int64_t)(c + 1) * len / TS_COLS);
            lo = 32767; hi = -32768;
            for (int32_t i = i0; i < i1 || i == i0; i++) { if (d[i] < lo) lo = d[i]; if (d[i] > hi) hi = d[i]; }
        }
        ts_lo[c] = (int8_t)(lo >> 8); ts_hi[c] = (int8_t)(hi >> 8);
    }
    op1_screen_draw(scr, dt);
    void *r = op1_raster();
    const int L = 16, W = TS_COLS, mid = 46, half = 26;
    int32_t a = 0, b = 1;
    char val[4][16];
    cw_halftone(r, 4, 98, 320, 106, 6, ts_floor);
    if (len >= TS_MIN_SPAN * 2) {
        int16_t kk[8] = { k[0], k[1] };
        ts_region(kk, len, &a, &b);
        int xa = L + (int)((int64_t)a * W / len), xb = L + (int)((int64_t)b * W / len);
        if (xb <= xa) xb = xa + 1;
        int head = L + (int)((int64_t)ts_pos * W / len);
        if (head < xa) head = xa;
        if (head > xb - 1) head = xb - 1;
        const int rev = ts_reverse(w);
        for (int c = 0; c < TS_COLS; c++) {
            int x = L + c, top = mid - (ts_hi[c] * half >> 7), bot = mid - (ts_lo[c] * half >> 7);
            int in = x >= xa && x < xb, played = ts_playing && (rev ? x >= head : x <= head);
            cw_box(r, x, top, 1, bot - top + 1, !in ? CW_DIM : played ? CW_WHITE : CW_GREY);
        }
        if (ts_playing) cw_box(r, head, mid - half, 1, half * 2 + 1, CW_RED);
        /* Clawd, below, holds the markers apart */
        const int str = ts_stretch(w), st = ts_semis(k[2]);
        int s = str ? 3 : st >= 12 ? 2 : st <= -12 ? 4 : 3, bw = 12 * s;
        if (str) { bw = (xb - xa) * 26 / 100 / s * s; bw = bw < 32 ? 32 : bw > 76 ? 76 : bw; }
        int cxm = (xa + xb) / 2;
        if (cxm < L + bw / 2) cxm = L + bw / 2;
        if (cxm > L + W - bw / 2) cxm = L + W - bw / 2;
        const int x = cxm - bw / 2, y = 104 - 10 * s, ay = y + 4 * s, pull = (int)(op1_sin((int32_t)(cw_hold(ts_t) * 90u) & 8191) >> 14);
        cw_box(r, xa - 2, mid - half, 2, ay + 2 * s - mid + half, CW_BLUE); cw_box(r, xa - 2, mid - half, 6, 3, CW_BLUE);
        cw_box(r, xb, mid - half, 2, ay + 2 * s - mid + half, CW_GREEN); cw_box(r, xb - 4, mid - half, 6, 3, CW_GREEN);
        if (xa < x) { cw_box(r, xa, ay + pull, x - xa, s, CW_CLAWD); cw_box(r, xa - 3, ay + pull - s / 2, 5, 2 * s, CW_CLAWD); }
        if (xb > x + bw) { cw_box(r, x + bw, ay - pull, xb - x - bw, s, CW_CLAWD); cw_box(r, xb - 1, ay - pull - s / 2, 5, 2 * s, CW_CLAWD); }
        cw_box(r, x, y, bw, 8 * s, CW_CLAWD);
        for (int q = 1; q <= 3; q += 2) { cw_box(r, x + q * s, y + 8 * s, s, 2 * s, CW_CLAWD); cw_box(r, x + bw - (q + 1) * s, y + 8 * s, s, 2 * s, CW_CLAWD); }
        const int look = !ts_playing ? 0 : head < cxm - 8 ? -(s / 2) : head > cxm + 8 ? s / 2 : 0, e1 = x + 2 * s, e2 = x + bw - 3 * s;
        if (cw_blink(ts_t)) { cw_box(r, e1 - s / 2, y + 3 * s, 2 * s, s / 2, CW_BLACK); cw_box(r, e2 - s / 2, y + 3 * s, 2 * s, s / 2, CW_BLACK); }
        else { cw_box(r, e1 + look, y + 2 * s, s, 2 * s, CW_BLACK); cw_box(r, e2 + look, y + 2 * s, s, 2 * s, CW_BLACK); }
    } else {                                                            /* nothing recorded: Clawd waits by an empty line */
        cw_pose p = { 0 };
        p.eyes = (int8_t)(cw_blink(ts_t) ? CW_EYES_SHUT : CW_EYES_OPEN);
        for (int x = L; x < L + W; x += 6) cw_box(r, x, mid, 3, 1, CW_DIM);
        cw_str_mid(r, 160, 26, "record a sample in the sampler", 1, CW_GREY);
        cw_str_mid(r, 160, 36, "or press red to load one", 1, CW_DIM);
        cw_clawd(r, 142, 74, 3, &p);
    }
    if (op1_shift_held()) {
        cw_put(val[0], ts_once(w) ? "once" : "loop"); cw_put(val[1], ts_reverse(w) ? "on" : "off");
        cw_put(val[2], ts_stretch(w) ? "stretch" : "repitch");
    } else {
        cw_put(cw_tenths(val[0], (int32_t)((int64_t)a * 10 / 44100)), "s");
        cw_put(cw_tenths(val[1], (int32_t)((int64_t)b * 10 / 44100)), "s");
        int st = ts_semis(k[2]); char *q = val[2];
        if (st > 0) *q++ = '+';
        cw_put(cw_num(q, st), "st");
    }
    cw_put(cw_num(val[3], ts_bpm(k[3])), "bpm");
    int16_t fill[4] = { k[0], k[1], k[2], k[3] };
    if (op1_shift_held()) { fill[0] = (int16_t)(ts_once(w) ? 32767 : 0); fill[1] = (int16_t)(ts_reverse(w) ? 32767 : 0); fill[2] = (int16_t)(ts_stretch(w) ? 32767 : 0); }
    cw_frame_draw(r, "clawd stretch", len < TS_MIN_SPAN * 2 ? "no sample" : op1_shift_held() ? "shift" : ts_stretch(w) ? "stretch" : "repitch",
                  op1_shift_held() ? lab2 : lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_timestretch = { ts_screen_init, ts_screen_update };
