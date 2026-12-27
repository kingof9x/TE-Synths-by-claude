/* "macro osc" for the original OP-1 (op1r plugin): one oscillator with eight models, each shaped by two knobs.
 *   blue   model (1..8)      green  timbre      white  color      red  tone: dark .. open
 *   1 saw sq   saw to square to thin pulse            | a second, detuned copy
 *   2 super    seven saws: how far apart they are     | how loud the six side saws are
 *   3 sync     a synced oscillator, 1x .. 8x the note | saw .. sine
 *   4 fold     a sine pushed through a wavefolder     | lopsided folding
 *   5 fm       two sines: how hard one bends the other| the ratio between them (0.5 .. 7)
 *   6 vowel    two formants: the lower one, 200..1000 Hz | the upper one, 800..3000 Hz
 *   7 pluck    a plucked string: how long it rings    | how bright the pluck is
 *   8 noise    noise through a filter on the note: how much it rings | band .. low pass
 * This is NOT a port of Mutable Instruments Braids, which the OP-1 Field "macro osc" is (47 models, C++): it is a
 * small new oscillator of the same kind, written for op1r's rules (C, 16-bit products, no division per sample).
 * The pluck takes its pitch when the note starts and does not glide.
 * The firmware's envelope and level come after this engine, as for every synth.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"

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
 * The model's name in big letters. Clawd stands in the middle of two braids of three strands (blue, green, white),
 * clamped in red at each end: timbre opens the braids, color twists them, and they run while a note sounds. Tone
 * lights the stars. */
static uint32_t mo_t, mo_run;
static int mo_age = 10000, mo_was;

static void mo_screen_init(void *scr) { (void)scr; }
static int mo_hills(int x, int y)
{
    int a = 106 - 12 - ((op1_sin((x * 53 + 800) & 8191) * 7 + op1_sin((x * 143 + 2400) & 8191) * 3) >> 15);
    int b = 106 - 6 - ((op1_sin((x * 88 + 4500) & 8191) * 4 + op1_sin((x * 237 + 5300) & 8191) * 2) >> 15);
    return y > b ? 3 : y > a ? 1 : 0;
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
    const cw_hop hop = cw_jump(mo_age, 16, 5);
    const int cx = 160, y0 = 58 - hop.up + hop.squash, cy = y0 + 12;
    cw_str_mid(r, cx, 22, mo_name[model], 3, CW_WHITE);
    /* stars: letters, twinkling; tone lights more of them */
    for (int i = 0; i < 34; i++) {
        int x = 6 + (int)(cw_hash((unsigned)i, 1) % 51u) * 6, y = 22 + (int)(cw_hash((unsigned)i, 2) % 8u) * 6;
        if (x > cx - 62 && x < cx + 56 && y < 48) continue;
        int tw = cw_hash((unsigned)i, mo_t / 50 + cw_hash((unsigned)i, 0) % 9u) < 64;
        if (tw) cw_str(r, x, y, "+", 1, (int)cw_hash((unsigned)i, 3) * 128 < k[3] ? CW_GREY : CW_DIM);
        else cw_box(r, x + 2, y + 5, 1, 1, CW_DIM);
    }
    cw_halftone(r, 4, 82, 320, 106, 6, mo_hills);
    /* the braids */
    const int amp = 4 + (k[1] * 13 >> 15) + (on ? 1 : 0);
    const int32_t tws = 9830 + (k[2] * 27853 >> 15);                 /* turns along a braid, 8192 = one */
    for (int sd = -1; sd <= 1; sd += 2)
        for (int u = 0; u < 114; u += 3) {
            const int open = u < 18 ? 6 + u : 24;                    /* the strands start together at Clawd */
            const int32_t ph = (int32_t)((uint32_t)(u * tws / 114) - mo_run);
            int yy[3], zz[3], ord[3] = { 0, 1, 2 };
            for (int i = 0; i < 3; i++) {
                yy[i] = cy + u / 14 + ((op1_sin((ph + i * 2731) & 8191) * amp) >> 9) * open * (342 - u) / (24 * 342 * 64);
                zz[i] = op1_sin((2 * (ph + i * 2731) + 2048) & 8191);
            }
            for (int i = 0; i < 2; i++) for (int j = 0; j < 2 - i; j++) if (zz[ord[j]] > zz[ord[j + 1]]) { int t = ord[j]; ord[j] = ord[j + 1]; ord[j + 1] = t; }
            const int x = sd > 0 ? cx + 27 + u : cx - 29 - u;
            for (int i = 0; i < 3; i++) {
                if (i == 2) cw_box(r, x, yy[ord[i]] - 4, 3, 8, CW_BLACK);    /* the strand in front keeps a dark edge */
                cw_box(r, x, yy[ord[i]] - 3, 3, 5, CW_KNOB[ord[i]]);
            }
        }
    for (int sd = -1; sd <= 1; sd += 2) {                            /* the clamps at the ends */
        const int x = cx + sd * 143, y = cy + 6;
        cw_box(r, x - 10, y - 6, 6, 12, CW_RED); cw_box(r, x + 4, y - 6, 6, 12, CW_RED); cw_box(r, x - 4, y - 2, 8, 4, CW_RED);
        cw_box(r, x - 1, y - 1, 2, 2, CW_WHITE);
    }
    /* Clawd, a braid in each hand */
    cw_pose p = { 0 };
    p.arm_l = p.arm_r = CW_NO_ARM;
    p.eyes = (int8_t)(cw_blink(mo_t) ? CW_EYES_SHUT : on ? CW_EYES_HAPPY : CW_EYES_OPEN);
    cw_clawd(r, cx - 24, y0, 4, &p);
    cw_box(r, cx - 28, cy - 8, 4, 16, CW_RED); cw_box(r, cx + 24, cy - 8, 4, 16, CW_RED);
    cw_box(r, cx - 40, y0 + 24, 16, 4, CW_CLAWD); cw_box(r, cx + 24, y0 + 24, 16, 4, CW_CLAWD);

    char val[4][16];
    cw_put(val[0], mo_name[model]);
    cw_pct(val[1], k[1]);
    if (model == 4) { static const char *const rn[8] = { "0.5", "1", "1.5", "2", "3", "4", "5", "7" };
                      cw_put(cw_put(val[2], "x"), rn[(k[2] * 8) >> 15 > 7 ? 7 : (k[2] * 8) >> 15]); }
    else cw_pct(val[2], k[2]);
    cw_pct(val[3], k[3]);
    char tag[16]; cw_put(cw_num(cw_put(tag, "model "), model + 1), " of 8");
    cw_frame_draw(r, "clawd macro osc", tag, lab, (const char (*)[16])val, k);
}

const op1_screen_t SCREEN_macroosc = { mo_screen_init, mo_screen_update };
