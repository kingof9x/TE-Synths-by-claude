/* "acid rain" for the original OP-1 (op1r plugin): a TB-303 voice with accent and slide lanes and corrosion.
 *   blue   cutoff, 30 Hz .. 15 kHz             Shift + turn: accent lane  off / on / auto
 *   green  resonance                           Shift + turn: slide lane   off / on / auto
 *   white  envelope mod, 0 .. 5 octaves        Shift + turn: pH, 7.0 (clean) .. 3.0 (corroded: drive and even harmonics)
 *   red    decay, 40 .. 640 ms
 * Lanes: "on" accents / slides every note, "auto" lets the rain decide note by note (about one note in three is
 * accented and one in four slides, in a pattern that never quite repeats). A fresh sound has both lanes on auto.
 * Accent: the filter opens further and snaps shut faster, the note is louder, and accents close together build up.
 * Slide: the pitch glides from the previous note in about 60 ms and the filter envelope carries on instead of starting
 * again; the previous note's voice is closed. It needs no play mode: any two notes in a row can slide.
 *
 * The voice is op1r's blot (plugins/blot, Copyright (C) 2026 pcppcp, GPL-3.0-or-later with the OP-1 firmware
 * permission): its polyBLEP saw (acidrain_dsp.S, the C twin below) and its TB-303 ladder after Open303's TeeBeeFilter
 * (Robin Schmidt, MIT License, (c) 2009 Robin Schmidt, rs-met.com), with blot_tables.h unchanged. The lanes, the
 * build-up and the corrosion follow Acid Rain for the OP-XY by frankoooooooo (github.com/frankoooooooo/acid-rain, MIT),
 * which is also what the OP-1 Field version in op-1-field/synths-and-effects runs; none of that code is used here.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"
#include "blot_tables.h"

typedef struct {
    uint32_t vtable;            /* the firmware's: never written */
    uint16_t tag;               /* AR_TAG once note_on has set this voice's state up */
} ar_voice;
#define AR_TAG 0xAC1D

/* the voice's state lives here, not in the 32 bytes of the voice object: a slide copies it from voice to voice */
typedef struct {
    uint32_t ph;                /* oscillator phase */
    int32_t  y[4], hp;          /* ladder stages and feedback high-pass, Q20 */
    int32_t  env;               /* filter envelope, Q24 */
    int32_t  off;               /* slide: what is left of the way from the previous pitch, as an increment */
    int32_t  va;                /* the voice's own gate, Q15: 32767, falling fast once a slide took the line over */
    uint32_t inc;               /* the last increment played (the next slide starts there) */
    uint8_t  fresh, acc, slide, cut, gate;
} ar_state;
static ar_state ar_s[OP1_VOICES];
static int8_t ar_newest = -1;   /* the voice of the last note */
static uint32_t ar_seed = 0x2545F491u;
static int32_t ar_build;        /* accent build-up, Q15 */

volatile int16_t ar_level[OP1_VOICES];   /* filter envelope per voice, Q15 (screen) */
volatile uint8_t ar_lane[16];            /* the last sixteen notes: bit 0 accent, bit 1 slide (screen) */
volatile uint32_t ar_count;              /* notes so far (screen) */

#define AR_ACCENT_TAU(t) (30 + (((t) * 5) >> 4))
#define AR_HP_C 693
#define AR_R_MAX 32440
#define AR_STATE_MAX (1 << 24)

/* a lane's word -> 0 off, 1 on, 2 auto; an unset word (0) is auto */
static inline int ar_choice(int16_t w) { return w <= 0 ? 2 : w < 10923 ? 0 : w < 21846 ? 1 : 2; }

static void ar_note_on(void *self, const int16_t *params)
{
    ar_voice *v = (ar_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    if (vi >= OP1_VOICES) return;
    ar_state *s = &ar_s[vi];
    v->tag = 0;
    ar_seed = ar_seed * 1664525u + 1013904223u;                        /* the rain */
    unsigned rain = ar_seed >> 16;
    int a = ar_choice(params[5]), sl = ar_choice(params[6]);
    s->acc = a == 1 || (a == 2 && (rain & 255u) < 80u);
    s->slide = ar_newest >= 0 && ar_newest != (int)vi && (sl == 1 || (sl == 2 && ((rain >> 8) & 255u) < 64u));
    s->env = 1 << 24;
    s->off = 0; s->va = 32767; s->cut = 0; s->gate = 1;
    s->fresh = 1;                                                       /* the first render finishes the set-up */
    if (s->acc) ar_build += ((32767 - ar_build) * 13107) >> 15;        /* 0.4 of the way up on each accent */
    uint32_t n = ar_count;
    ar_lane[n & 15u] = (uint8_t)(s->acc | (s->slide << 1));
    ar_count = n + 1;
    v->tag = AR_TAG;
}
static void ar_note_off(void *self)
{
    unsigned vi = (unsigned)op1_voice_index(self);
    if (vi < OP1_VOICES) ar_s[vi].gate = 0;
}

static inline int32_t clip(int32_t x, int32_t m) { return x > m ? m : (x < -m ? -m : x); }
static inline int32_t soft(int32_t x)    /* x - x^3 / 3 on +-32767 */
{
    x = clip(x, 32767);
    int32_t x2 = (x * x) >> 15;
    return x - ((((x2 * x) >> 15) * 10923) >> 15);
}
static inline int32_t mq16(int32_t d, uint32_t c)                       /* d c / 65536, two 16-bit products */
{
    return (d >> 16) * (int32_t)c + (int32_t)((((uint32_t)d & 0xFFFFu) * c) >> 16);
}

/* blot's block: the layout up to w is read by offset in acidrain_dsp.S */
typedef struct {
    uint32_t p;                 /*  0 */
    int32_t  y[4];              /*  4 */
    const int32_t *inc;         /* 20 */
    int16_t *out;               /* 24 */
    int32_t  k;                 /* 28 (unused) */
    int32_t  wave;              /* 32 always 0 here: a saw */
    int32_t  cd;                /* 36 (unused) */
    int32_t  gain;              /* 40 */
    int32_t  rinv;              /* 44 */
    int32_t  sh;                /* 48 */
    int16_t  g[16];             /* 52 (unused) */
    uint32_t w;                 /* 84 */
    int32_t  hp;                /* 88 */
    uint16_t b0[16];            /* 92 */
    uint16_t kq[16];            /* 124 */
    uint16_t gg[16];            /* 156 */
    int32_t  even;              /* corrosion: even harmonics, Q15 */
} ar_blk;
#ifdef __bfin__
_Static_assert(__builtin_offsetof(ar_blk, inc) == 20 && __builtin_offsetof(ar_blk, wave) == 32 && __builtin_offsetof(ar_blk, rinv) == 44 &&
               __builtin_offsetof(ar_blk, w) == 84, "ar_blk layout (acidrain_dsp.S)");
#endif

static inline int32_t ar_frac(uint32_t q, int sh, uint32_t rinv)
{
    uint32_t a = q >> sh; if (a > 65535u) a = 65535u;
    uint32_t t = (a * rinv) >> 14;
    return t > 32767u ? 32767 : (int32_t)t;
}
static inline int32_t ar_saw(uint32_t q, int sh, uint32_t rinv)
{
    int32_t x = (int32_t)(q ^ 0x80000000u) >> 16;
    int32_t e = 32768 - ar_frac(q, sh, rinv), t = 32768 - ar_frac(0u - q, sh, rinv);
    x += ((e * e) >> 15) - ((t * t) >> 15);
    return clip(x, 32767);
}
#if defined(__bfin__) && !defined(ACIDRAIN_C_REF)
void ar_osc(ar_blk *b);                                                 /* acidrain_dsp.S */
#else
static void ar_osc(ar_blk *b)
{
    uint32_t p = b->p;
    const int32_t sh = b->sh;
    const uint32_t rinv = (uint32_t)b->rinv;
    for (int n = 0; n < OP1_BLOCK; n++) {
        p += (uint32_t)b->inc[n];
        b->out[n] = (int16_t)(ar_saw(p, sh, rinv) >> 1);
    }
    b->p = p;
}
#endif

static void ar_ladder(ar_blk *b)
{
    int32_t y1 = b->y[0], y2 = b->y[1], y3 = b->y[2], y4 = b->y[3], hp = b->hp;
    const int32_t gain = b->gain, even = b->even;
    for (int j = 0; j < OP1_BLOCK / 8; j++) {
        const uint32_t c1 = b->b0[j], c2 = 2 * c1;
        const int32_t kq = b->kq[j], gg = b->gg[j];
        for (int i = 0; i < 8; i++) {
            const int n = j * 8 + i;
            int32_t s4 = clip(y4 >> 5, 65535);
            int32_t o = ((s4 * kq) >> 3) - hp;
            hp += mq16(o, AR_HP_C);
            int32_t u = (int32_t)b->out[n] * 32 - soft(clip(o >> 6, 32767)) * 64;
            y1 += mq16(u - y1 + y2, c2);
            y2 += mq16(y1 - 2 * y2 + y3, c1);
            y3 += mq16(y2 - 2 * y3 + y4, c1);
            y4 += mq16(y3 - 2 * y4, c1);
            int32_t v = clip(y4 >> 5, 32767);
            v = (v * gg) >> 12;
            if (even) { int32_t c = clip(v, 32767); v += (((c * c) >> 15) * even) >> 15; }   /* corrosion: lopsided */
            int32_t q = soft(v);
            q = clip(q + (q >> 1), 32767);
            b->out[n] = (int16_t)((q * gain) >> 15);
        }
    }
    b->y[0] = y1; b->y[1] = y2; b->y[2] = y3; b->y[3] = y4; b->hp = hp;
}

static ar_blk ar_b;                                                     /* the audio thread only, one voice at a time */
static int32_t ar_incs[OP1_BLOCK];                                      /* a sliding voice's increments */

static void ar_render(void *self, int16_t *out, const int16_t *params)
{
    ar_voice *v = (ar_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    const int16_t *venv = OP1_VOICE_ENV;
    if (v->tag != AR_TAG || vi >= OP1_VOICES || ar_s[vi].va < 8 ||
        (!ar_s[vi].gate && !ar_s[vi].fresh && venv[0] == 0 && venv[OP1_BLOCK - 1] == 0)) {
        for (int n = 0; n < OP1_BLOCK; n++) out[n] = 0;                 /* no note yet, closed, or released to silence */
        if (vi < OP1_VOICES) ar_level[vi] = 0;
        return;
    }
    ar_state *s = &ar_s[vi];
    const int32_t *inc = OP1_PITCH_INC;
    if (s->fresh) {                                                     /* the note's first block */
        s->fresh = 0;
        if (s->slide && ar_newest >= 0 && ar_newest != (int)vi) {
            ar_state *o = &ar_s[ar_newest];                             /* carry the line on from the previous voice */
            s->ph = o->ph; s->hp = o->hp; s->env = o->env;
            for (int i = 0; i < 4; i++) s->y[i] = o->y[i];
            int32_t d = (int32_t)(o->inc >> 1) - (int32_t)((uint32_t)inc[0] >> 1);
            s->off = clip(d, 1 << 28) * 2;
            o->cut = 1;
        }
        ar_newest = (int8_t)vi;
    }
    if (s->cut) s->va -= s->va >> 1;                                    /* a voice a slide closed: gone in a few ms */
    if (vi == (unsigned)ar_newest) ar_build -= ar_build >> 9;           /* the build-up falls away in about a second */

    ar_blk *b = &ar_b;
    int32_t acc = s->acc ? 20000 : 0;                                   /* accent amount, Q15 */
    int32_t base = (cw_k(params[0]) * (9 * 4096)) >> 15;                /* 30 Hz .. 15 kHz, Q12 octaves */
    base += (ar_build * 2458) >> 15;                                    /* build-up: up to 0.6 octave */
    int32_t em = ((cw_k(params[2]) * (5 * 4096)) >> 15) + ((acc * (2 * 4096)) >> 15);
    int32_t rk = cw_k(params[1]), rd = rk >> 11, rf = rk & 2047;
    int32_t r = ac_rsk[rd] + (((ac_rsk[rd + (rd < 16)] - ac_rsk[rd]) * rf) >> 11);
    if (r > AR_R_MAX) r = AR_R_MAX;
    int32_t kd = cw_k(params[3]) >> 11, kf = cw_k(params[3]) & 2047;
    int32_t tau = ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11);
    if (s->acc) tau = AR_ACCENT_TAU(tau);
    int32_t dstep = (int32_t)(1342177280 / (882 * tau));
    int32_t acid = cw_k(params[7]);                                     /* 0 = pH 7 */
    acid += ((32767 - acid) * (ar_build >> 2)) >> 15;                   /* deeper over accents close together */
    if (cw_k(params[7]) == 0) acid = 0;
    int32_t drive = 4096 + (acid >> 2);                                 /* 1x .. 3x, Q12 */
    b->even = acid >> 1;
    b->wave = 0;
    int32_t gain = 19661 + ((acc * 13106) >> 15);                       /* 0.6, an accent up to 1.0 */
    b->gain = (gain * s->va) >> 15;
    b->hp = clip(s->hp, AR_STATE_MAX);

    if (s->off) {                                                       /* slide: the rest of the way shrinks, tau 46 ms */
        const int32_t off = s->off;
        for (int n = 0; n < OP1_BLOCK; n++) {
            int32_t d = inc[n] + off;
            ar_incs[n] = d < 16384 ? 16384 : d;
        }
        s->off = off - (off >> 5);
        if (s->off > -256 && s->off < 256) s->off = 0;
        b->inc = ar_incs;
    } else b->inc = inc;
    uint32_t inc0 = (uint32_t)b->inc[0] < 16384u ? 16384u : (uint32_t)b->inc[0];
    int sh = 0;
    while ((inc0 >> sh) >= 32768u) sh++;
    b->sh = sh;
    b->rinv = (int32_t)((1u << 29) / (inc0 >> sh));
    b->w = inc0 < (1u << 28) ? (2 * inc0 > 65536u ? 2 * inc0 : 65536u) : 0;

    b->p = s->ph;
    for (int i = 0; i < 4; i++) b->y[i] = clip(s->y[i], AR_STATE_MAX);
    int32_t env = s->env < 0 ? 0 : (s->env > (1 << 24) ? 1 << 24 : s->env);
    for (int j = 0; j < OP1_BLOCK / 8; j++) {
        env -= (env >> 12) * (dstep >> 4) >> 8;
        int32_t o = base + ((env >> 9) * em >> 15);
        if (o > (AC_G_N - 1) * 512 - 1) o = (AC_G_N - 1) * 512 - 1;
        int32_t i = o >> 9, f = o & 511;
        int32_t kp = ac_kp[i] + (((ac_kp[i + 1] - ac_kp[i]) * f) >> 9);
        b->b0[j] = (uint16_t)(ac_b0[i] + (((ac_b0[i + 1] - ac_b0[i]) * f) >> 9));
        b->kq[j] = (uint16_t)((kp * r) >> 15);
        int32_t g = (kp * 15421) >> 14;
        g = (((g - 4096) * r) >> 15) + 4096;
        g = (g * (32768 + r)) >> 15;
        g = (g * drive) >> 12;
        b->gg[j] = (uint16_t)(g > 65535 ? 65535 : g);
    }
    b->out = out;
    ar_osc(b);
    ar_ladder(b);
    s->ph = b->p; for (int i = 0; i < 4; i++) s->y[i] = b->y[i];
    s->hp = b->hp;
    s->env = env;
    s->inc = (uint32_t)b->inc[OP1_BLOCK - 1];
    ar_level[vi] = (int16_t)(s->cut ? 0 : env >> 9);
}

const op1_engine_t ENGINE_acidrain = { ar_note_on, ar_render, ar_note_off,
                                       { OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * Clawd stands in the rain under an acid smiley umbrella, at the edge of the water. Each note drops a ring on the
 * water: cutoff (blue) spaces the rings, resonance (green) adds rings, env mod (white) slants the rain, decay (red)
 * keeps the rings longer. An accented note is a red ring, bolt eyes and a flash of lightning. pH (Shift + white)
 * thickens the rain. The rain, the water and the rings are drawn in letters, the clouds in halftone dots. */
static const uint8_t AR_ACID[4] = { 0xF5, 0xCF, 0x3A, 0xFF };
static uint32_t ar_t, ar_seen;
static struct { int16_t x; uint8_t acc, on; uint32_t born; } ar_ring[3];
static uint8_t ar_ring_next;
static uint32_t ar_bolt_until, ar_bolt_x;

static void ar_screen_init(void *scr) { (void)scr; }

static void ar_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "cutoff", "reso", "env mod", "decay" };
    static const char *const lab2[4] = { "accent", "slide", "ph", "decay" };
    static const char *const choice[3] = { "off", "on", "auto" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4], wsh[8];
    op1_synth_knobs_live(slot, k);
    const int16_t *w = op1_knobs_shown(0, 0, op1_synth_knobs(slot), wsh);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    ar_t++;
    uint32_t count = ar_count;
    if (count != ar_seen) {                                             /* a new note: a ring, and a bolt if accented */
        uint8_t ln = ar_lane[(count - 1) & 15u];
        ar_ring[ar_ring_next].x = (int16_t)(24 + cw_hash(count, 5) * 272 / 255);
        ar_ring[ar_ring_next].acc = ln & 1; ar_ring[ar_ring_next].on = 1; ar_ring[ar_ring_next].born = ar_t;
        ar_ring_next = (uint8_t)((ar_ring_next + 1) % 3);
        if (ln & 1) { ar_bolt_until = ar_t + 9; ar_bolt_x = cw_hash(count, 9) & 1 ? 56 : 256; }
        ar_seen = count;
    }
    int hit = ar_t < ar_bolt_until;
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    const int cx = 160, wy = 86;
    int lv = 0;
    for (int i = 0; i < OP1_VOICES; i++) if (ar_level[i] > lv) lv = ar_level[i];
    const int by = wy - 39 + (lv > 26000 ? 2 : 0);
    /* clouds: halftone dots, drifting, brighter in a flash */
    for (int y = 20; y < 46; y += 6)
        for (int x = 4; x < 320; x += 6) {
            if (x > cx - 44 && x < cx + 46) continue;
            int u = x + (int)(ar_t >> 3);
            int band = 9 + ((op1_sin((u * 39) & 8191) * 7 + op1_sin((u * 98 + 2400) & 8191) * 5) >> 15) - (y - 20);
            if (band > 0) cw_box(r, x, y, band > 8 ? 2 : 1, band > 8 ? 2 : 1, hit || band > 12 ? CW_GREY : CW_DIM);
        }
    /* rain: strokes on a grid of letter cells, slanting with env mod, thicker as the pH falls */
    const int slant = k[2] > 16384, dens = 34 + (cw_k(w[7]) * 140 >> 15);
    for (int c = 0; c < 53; c++)
        for (int row = 0; row < 8; row++) {
            int x = 4 + c * 6, y = 20 + row * 8, col = slant ? c + row : c;
            if ((int)cw_hash((unsigned)col, 7) > dens) continue;
            unsigned q = ((unsigned)row + 4000u - ar_t / (3u + (cw_hash((unsigned)col, 3) & 3u)) + cw_hash((unsigned)col, 1)) % 26u;
            if (q > 2) continue;
            int dx = x + 3 - cx;
            if (dx > -42 && dx < 44 && y > by - 34) continue;          /* dry under the umbrella */
            const uint8_t *cc = hit ? CW_WHITE : q == 0 ? CW_GREY : CW_DIM;
            if (slant) cw_ln(r, x + 4, y, x + 1, y + 6, 1, cc); else cw_box(r, x + 2, y, 1, 6, cc);
        }
    /* water: three rows of letters, moving */
    for (int row = 0; row < 3; row++)
        for (int c = 0; c < 53; c++) {
            int32_t wv = op1_sin((int32_t)((unsigned)(c * 410 + row * 2460) + (row & 1 ? ar_t * 50u : 0u - ar_t * 50u)) & 8191)
                       + op1_sin((int32_t)((unsigned)(c * 1065 + row * 5730) - ar_t * 69u) & 8191);
            if (wv > 11500) cw_str(r, 4 + c * 6, wy + 1 + row * 6, wv > 42000 ? "~" : wv > 26000 ? "-" : ".", 1, CW_DIM);
        }
    /* a ring of letters for each note: cutoff spaces them, resonance counts them, decay keeps them */
    int life = 19 + (k[3] * 69 >> 15), nring = 1 + (k[1] * 3 >> 15), gap = 5 + ((32767 - k[0]) * 12 >> 15);
    for (int e = 0; e < 3; e++) {
        if (!ar_ring[e].on) continue;
        int age = (int)(ar_t - ar_ring[e].born);
        if (age > life) { ar_ring[e].on = 0; continue; }
        const int left = (life - age) * 10 / life;                       /* 10 fresh .. 0 gone */
        for (int q = 0; q < nring; q++) {
            int R = age * 3 / 4 + 4 - q * gap;
            if (R < 3) continue;
            const uint8_t *c = ar_ring[e].acc ? CW_RED : left > 3 ? CW_BLUE : CW_GREY;
            int m = R < 9 ? 8 : R > 16 ? 16 : R;
            for (int i = 0; i < m; i++) {
                int32_t a = i * 8192 / m;
                int x = ar_ring[e].x + (int)(R * op1_sin((a + 2048) & 8191) >> 15), y = wy + 9 + (int)(R * op1_sin(a) >> 17);
                if (x > 6 && x < 310 && y > wy - 3 && y < 99) cw_str(r, x - 2, y - 3, left > 7 ? "o" : left > 3 ? "*" : ".", 1, c);
            }
        }
    }
    /* lightning on an accent */
    if (hit) {
        int x = (int)ar_bolt_x, y = 22;
        for (int i = 0; i < 5; i++) { int nx = x + (i & 1 ? 9 : -8); cw_ln(r, x, y, nx, y + 11, 2, CW_WHITE); x = nx; y += 11; }
    }
    /* Clawd under the acid smiley umbrella */
    cw_pose p = { 0 };
    p.eyes = (int8_t)(hit ? CW_EYES_BOLT : cw_blink(ar_t) ? CW_EYES_SHUT : CW_EYES_OPEN);
    p.squash = (int8_t)(hit ? 2 : 0);                                   /* a flinch at the lightning */
    cw_clawd(r, cx - 24, by, 4, &p);
    cw_box(r, cx + 29, by - 16, 2, 36, CW_WHITE); cw_box(r, cx + 25, by + 20, 6, 2, CW_WHITE);      /* the handle */
    const int ux = cx + 2, uy = by - 10;
    for (int i = 0; i < 10; i++) {                                       /* the dome: rows of a half disc */
        static const uint8_t half[10] = { 12, 20, 25, 29, 32, 34, 36, 37, 38, 38 };
        cw_box(r, ux - half[i], uy - 20 + i * 2, half[i] * 2, 2, AR_ACID);
    }
    for (int i = 0; i < 5; i++) cw_box(r, ux - 36 + i * 16, uy, 8, 2, AR_ACID);
    cw_box(r, ux - 1, uy - 24, 2, 4, CW_WHITE);
    cw_box(r, ux - 8, uy - 16, 4, 6, CW_BLACK); cw_box(r, ux + 4, uy - 16, 4, 6, CW_BLACK);          /* its face */
    {
        static const int8_t smile[10][2] = { { -14, -10 }, { -12, -8 }, { -10, -6 }, { -8, -4 }, { -4, -4 }, { 0, -4 }, { 4, -4 },
                                             { 8, -6 }, { 10, -8 }, { 12, -10 } };
        for (int i = 0; i < 10; i++) cw_box(r, ux + smile[i][0], uy + smile[i][1], smile[i][0] >= -8 && smile[i][0] < 8 ? 4 : 2, 2, CW_BLACK);
    }
    cw_box(r, cx - 27, wy + 1, 54, 3, CW_BLACK);                         /* the puddle Clawd stands in */
    for (int i = 0; i < 9; i++) cw_str(r, cx - 27 + i * 6, wy, "~", 1, i & 1 ? CW_BLUE : CW_GREY);

    char val[4][16];
    if (op1_shift_held()) {
        cw_put(val[0], choice[ar_choice(w[5])]); cw_put(val[1], choice[ar_choice(w[6])]);
        cw_tenths(val[2], 70 - (cw_k(w[7]) * 40 >> 15));
    } else {
        int32_t o = k[0] * 9, oi = o >> 15, of = o & 32767;                     /* 30 Hz x 2^(9 k), as blot shows it */
        int32_t hz = (30 << oi) * (32768 + (int32_t)(((int64_t)of * (21529 + (11239 * of >> 15))) >> 15)) >> 15;
        if (hz < 1000) cw_put(cw_num(val[0], hz), "hz"); else cw_put(cw_tenths(val[0], hz / 100), "khz");
        cw_pct(val[1], k[1]); cw_pct(val[2], k[2]);
    }
    int32_t kd = k[3] >> 11, kf = k[3] & 2047;
    cw_put(cw_num(val[3], ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11)), "ms");
    int16_t fill[4] = { k[0], k[1], k[2], k[3] };
    if (op1_shift_held()) { fill[0] = (int16_t)(ar_choice(w[5]) * 16383); fill[1] = (int16_t)(ar_choice(w[6]) * 16383); fill[2] = (int16_t)cw_k(w[7]); }
    cw_frame_draw(r, "clawd acid rain", op1_shift_held() ? "shift" : "squelch", op1_shift_held() ? lab2 : lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_acidrain = { ar_screen_init, ar_screen_update };
