/* "clawd braids" for the original OP-1 (op1r plugin): one oscillator with eight models, each shaped by two knobs.
 *   blue   model (1..8)      green  timbre      white  color      red  tone: dark .. open
 *   1 saw sq   saw to square to thin pulse            | a second, detuned copy
 *   2 super    seven saws: how far apart they are     | how loud the six side saws are
 *   3 sync     a synced oscillator, 1x .. 8x the note | saw .. sine
 *   4 fold     a sine pushed through a wavefolder     | lopsided folding
 *   5 fm       two sines: how hard one bends the other| the ratio between them (0.5 .. 7)
 *   6 vowel    two formants: the lower one, 200..1000 Hz | the upper one, 800..3000 Hz
 *   7 pluck    a plucked string: how long it rings    | how bright the pluck is
 *   8 noise    noise through a filter on the note: how much it rings | band .. low pass
 * This is NOT a port of Mutable Instruments Braids, which the OP-1 Field "clawd braids" is (47 models, C++): it is a
 * small new oscillator of the same kind, written for op1r's rules (C, 16-bit products, no division per sample).
 * The pluck takes its pitch when the note starts and does not glide.
 * The firmware's envelope and level come after this engine, as for every synth.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"
#include "paisley.h"

enum { MO_MODELS = 8, MO_DL = 4096 };
static const char *const mo_name[MO_MODELS] = { "saw sq", "super", "sync", "fold", "fm", "vowel", "pluck", "noise" };

typedef struct {
    uint32_t vtable;        /* the firmware's: never written */
    uint16_t tag;           /* MO_TAG once note_on has set this voice up */
    uint8_t  fresh;         /* the note has just started: the pluck fills its string */
} mo_voice;
typedef char mo_size_check[sizeof(mo_voice) <= OP1_VOICE_SIZE ? 1 : -1];
#define MO_TAG 0x3A05

static struct {
    uint32_t ph[7];         /* oscillator phases (2^32 = one cycle) */
    int32_t  lp, a, b;      /* tone filter; model state */
    uint32_t seed;
    uint32_t period;        /* pluck: string length in samples, Q8 */
    uint16_t w;             /* pluck: write position */
    int16_t  dl[MO_DL];     /* pluck: the string */
} mo_s[OP1_VOICES];
volatile int16_t mo_level[OP1_VOICES];    /* block peak per voice (screen) */

static inline int mo_model(int16_t k) { int m = (cw_k(k) * MO_MODELS) >> 15; return m > MO_MODELS - 1 ? MO_MODELS - 1 : m; }
static inline uint32_t mo_rand(uint32_t *s) { *s = (*s >> 1) ^ ((0u - (*s & 1u)) & 0xB400u); return *s; }   /* 16 bits */
static inline int32_t mo_clip(int32_t x, int32_t m) { return x > m ? m : x < -m ? -m : x; }

/* a saw, +-32768, with its step rounded off (polyBLEP): r = 2^30 / (inc >> 8), worked out once per block */
static inline int32_t mo_saw(uint32_t ph, uint32_t inc, uint32_t r)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    if (ph < inc) {
        int32_t t = (int32_t)(((ph >> 8) * r) >> 15);
        if (t > 32767) t = 32767;
        s -= 2 * t - ((t * t) >> 15) - 32768;
    } else if (ph > 0u - inc) {
        int32_t t = (int32_t)((((0u - ph) >> 8) * r) >> 15);
        if (t > 32767) t = 32767;
        s -= ((t * t) >> 15) - 2 * t + 32768;
    }
    return s;
}

static void mo_note_on(void *self, const int16_t *params)
{
    mo_voice *v = (mo_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    (void)params;
    v->tag = 0;
    if (vi >= OP1_VOICES) return;
    uint32_t seed = 0xACE1u + vi * 977u;
    for (int i = 0; i < 7; i++) mo_s[vi].ph[i] = i ? mo_rand(&seed) << 16 : 0;      /* the side saws start apart */
    mo_s[vi].lp = mo_s[vi].a = mo_s[vi].b = 0;
    mo_s[vi].seed = seed;
    v->fresh = 1;
    v->tag = MO_TAG;
}
static void mo_note_off(void *self) { (void)self; }

static void mo_render(void *self, int16_t *out, const int16_t *params)
{
    static const int8_t det[7] = { 0, -30, -17, -6, 6, 17, 30 };
    static const uint8_t ratio[8] = { 1, 2, 3, 4, 6, 8, 10, 14 };            /* fm: halves */
    mo_voice *v = (mo_voice *)self;
    unsigned vi = (unsigned)op1_voice_index(self);
    if (v->tag != MO_TAG || vi >= OP1_VOICES) {
        for (int n = 0; n < OP1_BLOCK; n++) out[n] = 0;
        return;
    }
    const int32_t *pinc = OP1_PITCH_INC;
    const int16_t *sine = op1_sin_tab();
    const int model = mo_model(params[0]);
    const int32_t tim = cw_k(params[1]), col = cw_k(params[2]);
    int32_t tone = 800 + (cw_k(params[3]) >> 8) * (cw_k(params[3]) >> 8) * 2;
    if (tone > 32767) tone = 32767;
    const int32_t gain = op1_voice_vel_gain(self);
    uint32_t *ph = mo_s[vi].ph;
    int32_t a = mo_s[vi].a, b = mo_s[vi].b, lp = mo_s[vi].lp;
    uint32_t seed = mo_s[vi].seed;
    int32_t buf[OP1_BLOCK];
#define MO_INC(n) ({ uint32_t d_ = (uint32_t)pinc[n]; d_ < (1u << 12) ? (1u << 12) : d_ > (1u << 28) ? (1u << 28) : d_; })
    const uint32_t d0 = MO_INC(0);

    switch (model) {
    case 0: {                                                        /* saw sq */
        const uint32_t r = (1u << 30) / (d0 >> 8);
        const int32_t m = tim < 16384 ? tim * 2 : 32767;             /* how much of the second saw is taken away */
        const uint32_t pw = tim < 16384 ? 0x80000000u : 0x80000000u - (uint32_t)(tim - 16384) * 118000u;   /* 50 .. 5 % */
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t d = MO_INC(n), d2 = d + (d >> 8) + (d >> 9);            /* the copy: 10 cents up */
            ph[0] += d; ph[1] += d2;
            int32_t s = mo_saw(ph[0], d, r) - ((mo_saw(ph[0] + pw, d, r) * m) >> 15);
            if (col) s += ((mo_saw(ph[1], d2, r) - ((mo_saw(ph[1] + pw, d2, r) * m) >> 15)) * col) >> 15;
            buf[n] = (s * 5) >> 4;
        }
        break; }
    case 1: {                                                        /* super */
        const uint32_t r = (1u << 30) / (d0 >> 8);
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t d = MO_INC(n);
            int32_t side = 0;
            ph[0] += d;
            for (int i = 1; i < 7; i++) {
                const uint32_t di = d + (uint32_t)(((int32_t)(d >> 12) * det[i] * (tim >> 7)) >> 6);
                ph[i] += di;
                side += mo_saw(ph[i], di, r);
            }
            buf[n] = (mo_saw(ph[0], d, r) >> 1) + (((side >> 2) * col) >> 15);
        }
        break; }
    case 2: {                                                        /* sync */
        const uint32_t rat = 4096u + (uint32_t)((tim * 7) >> 3);     /* 1 .. 8, Q12 */
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t d = MO_INC(n);
            ph[0] += d;
            if (ph[0] < d) ph[1] = 0; else ph[1] += (d >> 12) * rat;
            const int32_t saw = (int32_t)(ph[1] >> 16) - 32768, sn = sine[ph[1] >> 19];
            const int32_t s = saw + (((sn - saw) * col) >> 15);
            buf[n] = (s * (32767 - (int32_t)(ph[0] >> 17))) >> 15;   /* fades out towards each restart */
        }
        break; }
    case 3: {                                                        /* fold */
        const int32_t g = 4096 + ((tim * 7) >> 3), off = col >> 1;
        for (int n = 0; n < OP1_BLOCK; n++) {
            ph[0] += MO_INC(n);
            const int32_t x = ((sine[ph[0] >> 19] * g) >> 12) + off;
            buf[n] = (sine[((uint32_t)x << 15) >> 19] * 5) >> 3;
        }
        break; }
    case 4: {                                                        /* fm */
        const uint32_t rt = ratio[(col * 8) >> 15 > 7 ? 7 : (col * 8) >> 15];
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t d = MO_INC(n);
            ph[0] += d; ph[1] += (d >> 1) * rt;
            const uint32_t dev = (uint32_t)(sine[ph[1] >> 19] * (tim >> 3)) << 5;
            buf[n] = (sine[(ph[0] + dev) >> 19] * 5) >> 3;
        }
        break; }
    case 5: {                                                        /* vowel */
        const uint32_t f1 = (uint32_t)(200 + ((tim * 800) >> 15)) * 48696u, f2 = (uint32_t)(800 + ((col * 2200) >> 15)) * 48696u;
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t d = MO_INC(n);
            ph[0] += d;
            if (ph[0] < d) ph[1] = ph[2] = 0; else { ph[1] += f1; ph[2] += f2; }
            int32_t w = 32767 - (int32_t)(ph[0] >> 17);
            w = (w * w) >> 15;
            buf[n] = ((sine[ph[1] >> 19] + (sine[ph[2] >> 19] >> 1)) * w) >> 16;
        }
        break; }
    case 6: {                                                        /* pluck */
        if (v->fresh) {                                              /* the pluck: noise the length of the string */
            uint32_t per = 0xFFFFFFFFu / (d0 >> 8);
            if (per > (uint32_t)(MO_DL - 4) << 8) per = (uint32_t)(MO_DL - 4) << 8;
            if (per < 4u << 8) per = 4u << 8;
            mo_s[vi].period = per;
            const int32_t br = 3000 + ((col * 29000) >> 15);
            int32_t f = 0;
            for (int i = 0; i < MO_DL; i++) {
                f += ((((int32_t)mo_rand(&seed) - 32768) / 2 - f) * br) >> 15;
                mo_s[vi].dl[i] = (int16_t)(i < (int)(per >> 8) + 2 ? f : 0);
            }
            mo_s[vi].w = (uint16_t)((per >> 8) + 2);
            a = 0;
        }
        const uint32_t per = mo_s[vi].period;
        const int32_t keep = 32200 + ((tim * 560) >> 15);            /* per trip round the string */
        const int32_t fr = (int32_t)(per & 255);
        uint32_t w = mo_s[vi].w;
        int16_t *dl = mo_s[vi].dl;
        for (int n = 0; n < OP1_BLOCK; n++) {
            const uint32_t rd = w - (per >> 8);
            const int32_t x0 = dl[rd & (MO_DL - 1)], x1 = dl[(rd - 1) & (MO_DL - 1)];
            const int32_t x = x0 + (((x1 - x0) * fr) >> 8);
            a = (x + a) >> 1;                                        /* the string loses its top as it rings */
            const int32_t y = (a * keep) >> 15;
            dl[w & (MO_DL - 1)] = (int16_t)y;
            a = x;
            w++;
            buf[n] = y * 2;
        }
        mo_s[vi].w = (uint16_t)(w & (MO_DL - 1));
        break; }
    default: {                                                       /* noise */
        int32_t f = (int32_t)(((d0 >> 12) * 12868u) >> 16);
        if (f > 26000) f = 26000;
        const int32_t q = 32768 - ((tim * 31000) >> 15);
        for (int n = 0; n < OP1_BLOCK; n++) {
            const int32_t in = ((((int32_t)mo_rand(&seed) - 32768) >> 1) * (q + 4000)) >> 15;
            a = mo_clip(a + ((f * b) >> 15), 60000);                                 /* low pass */
            const int32_t hp = mo_clip(in - a - ((q * b) >> 15), 60000);
            b = mo_clip(b + ((f * hp) >> 15), 60000);                                /* band pass */
            buf[n] = (b + (((a - b) * col) >> 15)) * 5;
        }
        break; }
    }
    v->fresh = 0;

    int32_t peak = 0;
    for (int n = 0; n < OP1_BLOCK; n++) {
        const int32_t x = mo_clip(buf[n], 32767);
        lp += (((x - lp) >> 1) * tone) >> 14;
        const int32_t y = op1_sat16((lp * gain) >> 15);
        out[n] = (int16_t)y;
        if (y > peak) peak = y; else if (-y > peak) peak = -y;
    }
    mo_s[vi].a = a; mo_s[vi].b = b; mo_s[vi].lp = lp; mo_s[vi].seed = seed;
    mo_level[vi] = (int16_t)(peak > 32767 ? 32767 : peak);
}

const op1_engine_t ENGINE_macroosc = { mo_note_on, mo_render, mo_note_off,
                                       { OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * After the art printed on the panel of the module this synth takes its idea from, in this OP-1's own colours: Clawd,
 * patched with dotted cables to two wheels, each a pair of paisleys curled round each other in a scalloped edge
 * (paisley.h), over typed dots and dashes and a woven strip. The wheels turn against each other. The wave runs round
 * inside each paisley: the model gives its turns and its overtone, timbre how high that stands, color a second wave in
 * the paisley's own colour, tone how many of the beads are lit. A note sends a light round the lace and along the cables. */
static uint32_t mo_t, mo_run;
static int mo_age = 10000, mo_was;

static void mo_screen_init(void *scr) { (void)scr; }
static const uint8_t MO_LIGHT[4] = { 0xCB, 0xCD, 0xCF, 0xFF }, MO_FOREST[4] = { 0x00, 0x78, 0x4C, 0xFF }, MO_WINE[4] = { 0xA0, 0x1F, 0x38, 0xFF };
enum { MO_LEFT = 44, MO_MIDDLE = 62, MO_STRIP = 100, MO_FLOOR = 95 };     /* the left wheel's middle; the right is its mirror image */

/* Q4 pixels about a wheel's middle, turned by the angle set, to a point of the screen in Q10 */
static int32_t mo_cos, mo_sin;
static op1_pt mo_at(int x, int y)
{
    op1_pt p = { CW_Q(MO_LEFT) + (x * mo_cos - y * mo_sin) / 512, CW_Q(MO_MIDDLE) + (x * mo_sin + y * mo_cos) / 512 };
    return p;
}
/* a line, and its mirror image on the other wheel in that one's colour */
static void mo_ln(void *r, op1_pt a, op1_pt b, int32_t w, const uint8_t *c, const uint8_t *d)
{
    cw_lnq(r, a.x, a.y, b.x, b.y, w, c);
    cw_lnq(r, CW_Q(320) - a.x, a.y, CW_Q(320) - b.x, b.y, w, d);
}
static void mo_dot(void *r, op1_pt p, int32_t size, const uint8_t *c, const uint8_t *d)
{
    p.x -= size / 2;
    const op1_pt q = { p.x + size, p.y };
    mo_ln(r, p, q, size, c, d);
}
/* the wave at an angle (8192 a turn), +-256 and a little */
static int mo_wave(int32_t ph, const int16_t *k, int model)
{
    return (op1_sin(ph & 8191) / 128 * 3 + op1_sin(ph * (2 + (model & 3)) & 8191) / 128 * (k[1] >> 8) / 40) / 4;
}
/* which points of a paisley's outline a coarse line keeps: the tail's sides are nearly straight, the head is round */
static const uint8_t MO_KEEP[] = { 0, 4, 7, 10, 13, 15, 17, 19, 21, 22, 24, 26, 28, 30, 33, 36, 39, 43 };
enum { MO_KEPT = sizeof MO_KEEP };
typedef char mo_keep_check[PAISLEY_POINTS == 44 ? 1 : -1];

static void mo_wheels(void *r, const int16_t *k, int model, int loud, int age)
{
    const int32_t turn = (int32_t)(mo_t * 11u / 2u);                                        /* 24 s a turn */
    const int struck = age < 21 ? age * PAISLEY_SCALLOPS / 21 : 99;
    mo_sin = op1_sin(turn & 8191);
    mo_cos = op1_sin((turn + 2048) & 8191);
    for (int i = 0; i < PAISLEY_LACE; i++) {
        const int j = i + 1 < PAISLEY_LACE ? i + 1 : 0, hit = i / PAISLEY_ARC == struck || i / PAISLEY_ARC == struck - 1;
        const uint8_t *c = hit ? CW_WHITE : CW_GREY;
        mo_ln(r, mo_at(PAISLEY_SCALLOP[i][0], PAISLEY_SCALLOP[i][1]), mo_at(PAISLEY_SCALLOP[j][0], PAISLEY_SCALLOP[j][1]), 1024, c, c);
    }
    op1_pt was = { 0, 0 };
    for (int e = 0; e < 2; e++) {                                                           /* the two paisleys, half a turn apart */
        const uint8_t *c = e ? CW_BLUE : CW_GREEN, *d = e ? CW_BLUE : CW_RED;
        const int32_t high = (20 + (k[1] * 58 >> 15)) * (100 + (loud * 156 >> 15)) / 256;    /* Q4 pixels */
        const int lit = 1 + (k[3] * 4 >> 15);
        if (e) { mo_sin = -mo_sin; mo_cos = -mo_cos; }
        for (int i = 0; i < MO_KEPT; i++) {
            const op1_pt p = mo_at(PAISLEY_AT[PAISLEY_EDGE][MO_KEEP[i]][0], PAISLEY_AT[PAISLEY_EDGE][MO_KEEP[i]][1]);
            if (i) mo_ln(r, was, p, 1100, MO_LIGHT, MO_LIGHT);
            was = p;
        }
        for (int i = 2; i < PAISLEY_POINTS; i += 5) {
            const int on = ((i / 5 - (int)(mo_t / 8)) & 3) < lit;
            mo_dot(r, mo_at(PAISLEY_AT[PAISLEY_BEADS][i][0], PAISLEY_AT[PAISLEY_BEADS][i][1]), on ? 1500 : 1200, on ? c : CW_GREY, on ? d : CW_GREY);
        }
        for (int pass = k[2] > 3000 ? 0 : 1; pass < 2; pass++)
            for (int i = 0; i < PAISLEY_POINTS; i += pass ? 2 - (i == 20 || i == 41 || i == 42) : 4 - (i == 40)) {
                int w = mo_wave(i * (3 + model / 2) * 190 + (int32_t)(mo_run & 8191u) + (pass ? 0 : 2500), k, model) * high / 256;
                if (!pass) w = w * (k[2] >> 7) / 256;
                w = w * op1_sin(i * 4096 / (PAISLEY_POINTS - 1)) / 32768;                   /* nothing at the tail's two ends */
                const int16_t *at = PAISLEY_AT[pass ? PAISLEY_WAVE : PAISLEY_SECOND][i], *out = PAISLEY_OUT[1 - pass][i];
                const op1_pt p = mo_at(at[0] + out[0] * w / 256, at[1] + out[1] * w / 256);
                if (i) mo_ln(r, was, p, pass ? 1500 : 1024, pass ? CW_WHITE : c, pass ? CW_WHITE : d);
                was = p;
            }
        for (int i = 0; i < PAISLEY_LEAVES - 2; i++) {
            const uint8_t *ink = i == (int)(mo_t / 14 % 4) ? CW_WHITE : CW_GREY;
            const op1_pt tip = mo_at(PAISLEY_LEAF[i][1][0], PAISLEY_LEAF[i][1][1]);
            mo_ln(r, mo_at(PAISLEY_LEAF[i][0][0], PAISLEY_LEAF[i][0][1]), tip, 1024, ink, ink);
            mo_ln(r, tip, mo_at(PAISLEY_LEAF[i][2][0], PAISLEY_LEAF[i][2][1]), 1024, ink, ink);
        }
        const op1_pt heart = mo_at(PAISLEY_HEART[0], PAISLEY_HEART[1]);                     /* the flower in the head */
        const int32_t size = 4 * 32 + loud / 1024;
        for (int j = 0; j < 4; j++) {
            const int32_t a = -3 * turn + j * 2048;
            const op1_pt p = { heart.x + op1_sin((a + 2048) & 8191) * size / 1024, heart.y + op1_sin(a & 8191) * size / 1024 };
            mo_dot(r, p, 1700, MO_LIGHT, MO_LIGHT);
        }
        mo_dot(r, heart, 2600, c, d);
        mo_dot(r, mo_at(PAISLEY_HOOK[0], PAISLEY_HOOK[1]), 2300, c, d);
    }
}
static int mo_size(int v) { return v < 0 ? -v : v; }
static int mo_far(int x, int y)                                      /* about how far (x, y) is from (0, 0): within 7 % */
{
    x = mo_size(x); y = mo_size(y);
    return x > y ? x + y * 3 / 8 : y + x * 3 / 8;
}
/* the sheet behind: dashes and dots, longer and lighter where a note's ring passes, and the woven strip along the bottom */
static void mo_sheet(void *r, int age)
{
    const int ring = age < 40 ? age * 5 : -999;
    for (int y = 26; y < 92; y += 12)
        for (int x = 94 + (y / 12 & 1) * 10; x < 222; x += 20) {
            int from = mo_far(x - 160, (y - 66) * 3 / 2) - ring;
            if (from < 0) from = -from;
            const int v = 40 + op1_sin((x * 40 + (int)mo_t * 20 + y * 90) & 8191) / 900 + (from < 16 ? (16 - from) * (40 - age) / 3 : 0);
            if (v < 24) continue;
            cw_box(r, x, y, v > 110 ? 5 : v > 56 ? 3 : 2, v > 110 ? 2 : 1, v > 160 ? CW_WHITE : v > 90 ? CW_GREY : CW_DIM);
        }
    cw_box(r, 0, MO_STRIP - 2, 320, 1, CW_DIM);
    for (int i = 0; i < 10; i++) {
        const int side = i < 5 ? -1 : 1, q = i < 5 ? i : 9 - i, x = side < 0 ? 89 + q * 14 : 230 - q * 14, on = age < 20 && mo_size(4 - q - age / 3) < 2;
        const uint8_t *c = on ? CW_GREEN : (q - (int)(mo_t / 16)) % 3 == 0 ? CW_GREY : CW_DIM;
        cw_ln(r, x + side * 3, MO_STRIP, x, MO_STRIP + 3, 1, c);
        cw_ln(r, x, MO_STRIP + 3, x + side * 3, MO_STRIP + 6, 1, c);
    }
    cw_box(r, 158, MO_STRIP + 1, 5, 5, age < 8 ? CW_WHITE : CW_GREY); cw_box(r, 160, MO_STRIP + 3, 1, 1, CW_BLACK);      /* the knot in the middle */
}
/* the dotted cables between the wheels and Clawd's hands: they swing as the wave does, and a note runs out along them */
static void mo_cables(void *r, const int16_t *k, int model, int loud, int age)
{
    const int high = (3 + (k[1] * 12 >> 15)) * (90 + (loud * 166 >> 15)) / 256;
    for (int j = 0; j < 3; j++)
        for (int i = 0; i <= 12; i += j == 1 ? 1 : 2) {
            const int q = i * 256 / 12, bow = op1_sin(q * 16) / 128, soft = q * q / 256 * (768 - 2 * q) / 256;
            int y = MO_MIDDLE - 16 + j * 14 + (MO_FLOOR - 13 + j * 2 - (MO_MIDDLE - 16 + j * 14)) * soft / 256;
            y += bow * (4 * (j * 2 - 1) + mo_wave(q * 40 - (int32_t)(mo_t * 48u) + j * 1400, k, model) * high / 256) / 256;
            y = y < 24 ? 24 : y > MO_FLOOR ? MO_FLOOR : y;
            const int on = age < 24 && mo_size(12 - i - age / 2) < 1, x = 87 + i * 5, z = on ? 4 : j == 1 ? 2 : 1;
            for (int e = 0; e < 2; e++)
                cw_box(r, e ? 320 - x - z / 2 : x - z / 2, y - z / 2, z, z, on || j == 1 ? CW_WHITE : j == 2 ? (e ? CW_RED : CW_GREEN) : CW_GREY);
        }
}

static void mo_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "model", "timbre", "color", "tone" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4];
    op1_synth_knobs_live(slot, k);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    const int model = mo_model(k[0]);
    int32_t lv = 0;
    for (int i = 0; i < OP1_VOICES; i++) {
        const mo_voice *v = (const mo_voice *)OP1_VOICE(i);
        if (v->tag == MO_TAG && mo_level[i] > lv) lv = mo_level[i];
    }
    const int on = lv > 600;
    mo_t++;
    mo_run += on ? 200 : 25;
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    if (on && !mo_was) mo_age = 0; else if (mo_age < 10000) mo_age++;   /* a note starts: a small jump */
    mo_was = on;
    const cw_hop hop = cw_jump(mo_age, 16, 8);
    mo_sheet(r, mo_age);
    mo_cables(r, k, model, lv > 32767 ? 32767 : (int)lv, mo_age);
    mo_wheels(r, k, model, lv > 32767 ? 32767 : (int)lv, mo_age);
    cw_pose p = { 0 };
    p.eyes = (int8_t)(cw_blink(mo_t) ? CW_EYES_SHUT : on ? CW_EYES_HAPPY : CW_EYES_OPEN);
    p.arm_l = p.arm_r = (int8_t)(hop.up > 1 ? 2 : 0);
    cw_clawd(r, 160 - 12, MO_FLOOR - 20 - hop.up + hop.squash, 2, &p);

    char val[4][16];
    cw_put(val[0], mo_name[model]);
    cw_pct(val[1], k[1]);
    if (model == 4) { static const char *const rn[8] = { "0.5", "1", "1.5", "2", "3", "4", "5", "7" };
                      cw_put(cw_put(val[2], "x"), rn[(k[2] * 8) >> 15 > 7 ? 7 : (k[2] * 8) >> 15]); }
    else cw_pct(val[2], k[2]);
    cw_pct(val[3], k[3]);
    char tag[16]; cw_put(cw_num(cw_put(tag, "model "), model + 1), " of 8");
    cw_frame_draw(r, "clawd braids", tag, lab, (const char (*)[16])val, k);
    for (int i = 0; i < 2; i++) {                                    /* the panel's own two labels, one on each wheel */
        const int w = cw_tw(lab[1 + i], 1), x = (i ? 320 - MO_LEFT : MO_LEFT) - w / 2;
        cw_box(r, x - 3, 88, w + 6, 11, i ? MO_WINE : MO_FOREST);
        cw_str(r, x, 90, lab[1 + i], 1, CW_WHITE);
    }
}

const op1_screen_t SCREEN_macroosc = { mo_screen_init, mo_screen_update };
