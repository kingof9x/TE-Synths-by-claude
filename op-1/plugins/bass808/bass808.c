/* "clawd 808 bass" for the original OP-1 (op1r plugin): a sine bass in the manner of a long 808 kick played as a note, two
 * octaves under the key, so the lowest F at octave 0 is 44 Hz.
 * A sine oscillator whose pitch starts high and drops to the played note (the punch), an exponential decay, an
 * optional octave-down sine and a noise click at the start, a soft-clipping drive and a one-pole tone filter.
 *   blue   punch: how far above the note the pitch starts, 0 .. 2 octaves      Shift + turn: punch time, 6 .. 120 ms
 *   green  decay: 0.15 .. 20 s to silence                                      Shift + turn: click
 *   white  drive: 1.5x .. 10x into a soft clip                                    Shift + turn: sub (octave down)
 *   red    tone: dark .. open
 * Slides use the OP-1's own portamento (mono or legato play mode): the pitch increments already hold the glide.
 * The firmware's envelope and level come after this engine, as for every synth.
 * The OP-1 Field version of this engine is op-1-field/bass-drums-and-sequencer (bass808); this is a new integer build for op1r's
 * rules (16-bit products, no division per sample), not a copy of that code.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"

typedef struct {
    uint32_t vtable;        /* the firmware's: never written */
    uint32_t ph, ph2;       /* oscillator and sub phases (2^32 = one cycle) */
    int32_t  amp;           /* decay envelope, Q30 */
    int32_t  lp;            /* tone filter state */
    int16_t  penv;          /* pitch envelope, Q15 */
    int16_t  cenv;          /* click envelope, Q15 */
    uint16_t seed;          /* click noise */
    uint16_t tag;           /* B8_TAG once note_on has set this voice up */
    uint8_t  gate;
} b8_voice;
typedef char b8_size_check[sizeof(b8_voice) <= OP1_VOICE_SIZE ? 1 : -1];
#define B8_TAG 0x0808

/* per 16 samples at 88.2 kHz, 17 points across a knob: decay (Q20) and punch time (Q16) */
static const uint16_t b8_decay[17] = { 8720, 6432, 4736, 3488, 2576, 1904, 1392, 1024, 752, 560, 416, 304, 224, 160,
                                       128, 96, 64 };
static const uint16_t b8_decay_ms[17] = { 150, 204, 276, 375, 509, 692, 939, 1274, 1730, 2348, 3188, 4328, 5875, 7975,
                                          10826, 14696, 19950 };
static const uint16_t b8_ptime[17] = { 1952, 1623, 1348, 1120, 930, 772, 641, 532, 442, 366, 304, 252, 209, 174, 144,
                                       119, 99 };
static const uint8_t b8_ptime_ms[17] = { 6, 7, 9, 11, 13, 15, 18, 22, 27, 32, 39, 47, 57, 68, 83, 100, 120 };
#define B8_PTIME_DEFAULT 11000   /* an unset Shift word (0) */

static inline int32_t b8_tab(const uint16_t *t, int32_t k)
{
    int32_t i = k >> 11, f = k & 2047;
    return t[i] + ((((int32_t)t[i + (i < 16)] - t[i]) * f) >> 11);
}
static inline int32_t b8_ptime_word(const int16_t *p) { return p[5] > 0 ? p[5] : B8_PTIME_DEFAULT; }

volatile int16_t b8_level[OP1_VOICES];   /* decay envelope per voice, Q15 (screen) */
volatile int16_t b8_pitch[OP1_VOICES];   /* pitch envelope per voice, Q15 (screen) */

static void b8_note_on(void *self, const int16_t *params)
{
    b8_voice *v = (b8_voice *)self;
    (void)params;
    v->tag = 0;                           /* the render leaves the voice alone until every field is set */
    v->ph = 0; v->ph2 = 0;                /* the sine starts at its zero crossing: no click of its own */
    v->amp = 1 << 30; v->lp = 0;
    v->penv = 32767; v->cenv = 32767;
    v->seed = 0xACE1;
    v->gate = 1;
    v->tag = B8_TAG;
}
static void b8_note_off(void *self) { ((b8_voice *)self)->gate = 0; }

static void b8_render(void *self, int16_t *out, const int16_t *params)
{
    b8_voice *v = (b8_voice *)self;
    if (v->tag != B8_TAG) {               /* a voice object another engine used last: silence until a note starts */
        for (int n = 0; n < OP1_BLOCK; n++) out[n] = 0;
        return;
    }
    const int32_t *inc = OP1_PITCH_INC;
    const int16_t *sine = op1_sin_tab();
    int32_t depth = (cw_k(params[0]) * 12288) >> 15;                 /* up to +3x the frequency, Q12 */
    int32_t kd = b8_tab(b8_decay, cw_k(params[1]));
    int32_t drive = 6144 + ((cw_k(params[2]) * 34816) >> 15);        /* 1.5x .. 10x, Q12 */
    int32_t tone = 600 + ((cw_k(params[3]) >> 8) * (cw_k(params[3]) >> 8) >> 1);   /* one-pole coefficient, Q15 */
    int32_t kp = b8_tab(b8_ptime, b8_ptime_word(params));
    int32_t click = 7000 + ((cw_k(params[6]) * 25767) >> 15), sub = cw_k(params[7]);
    int32_t norm = (32768 * 32768) / (32768 + sub + (click >> 1));   /* room for the sub and half the click, Q15 */
    int32_t gain = op1_voice_vel_gain(self);
    uint32_t ph = v->ph, ph2 = v->ph2;
    int32_t amp = v->amp, lp = v->lp, penv = v->penv, cenv = v->cenv;
    uint32_t seed = v->seed;

    for (int j = 0; j < OP1_BLOCK / 16; j++) {
        amp -= ((amp >> 16) * kd) >> 4;
        penv -= (penv * kp) >> 16;
        cenv -= (cenv * 9000) >> 16;                                 /* the click: about 1.3 ms */
        const int32_t pm = 4096 + ((depth * penv) >> 15);            /* pitch multiplier, Q12 */
        const int32_t a15 = (amp >> 15) * norm >> 15;
        const int32_t cl = (click * cenv) >> 15;
        for (int i = 0; i < 16; i++) {
            uint32_t d = (uint32_t)inc[j * 16 + i] >> 2;                 /* two octaves under the key */
            if (d > (1u << 28)) d = 1u << 28;
            d = (d >> 12) * (uint32_t)pm;
            ph += d;
            int32_t s = sine[ph >> 19];
            if (sub) { ph2 += d >> 1; s += (sine[ph2 >> 19] * sub) >> 15; }
            if (cl > 64) {
                seed = (seed >> 1) ^ ((0u - (seed & 1u)) & 0xB400u);  /* 16-bit noise */
                s += (((int32_t)seed - 32768) * cl) >> 15;
            }
            int32_t x = (s * a15) >> 15;
            x = (x * drive) >> 12;
            x = x > 32767 ? 32767 : (x < -32767 ? -32767 : x);
            x -= (((((x * x) >> 15) * x) >> 15) * 10923) >> 15;      /* soft clip x - x^3 / 3: +-21845 at the ends */
            x += x >> 1;
            lp += ((x - lp) * tone) >> 15;
            out[j * 16 + i] = op1_sat16((lp * gain) >> 15);
        }
    }
    v->ph = ph; v->ph2 = ph2; v->amp = amp; v->lp = lp;
    v->penv = (int16_t)penv; v->cenv = (int16_t)cenv; v->seed = (uint16_t)seed;
    unsigned vi = (unsigned)op1_voice_index(self);
    if (vi < OP1_VOICES) { b8_level[vi] = (int16_t)(amp >> 15); b8_pitch[vi] = (int16_t)penv; }
}

const op1_engine_t ENGINE_bass808 = { b8_note_on, b8_render, b8_note_off,
                                      { OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * Clawd, in headphones, stands on a speaker lying on the floor. Each note makes Clawd jump (blue: how high;
 * the punch time: how long), with a squash before and after. It and sends
 * rings of letters out across the floor for as long as the note rings. Drive (white) makes the letters heavier and
 * turns the peaks red, tone (red) brightens them. */
static uint32_t b8_t;
static int32_t b8_seen, b8_age = 10000;

static void b8_screen_init(void *scr) { (void)scr; }

static void b8_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "punch", "decay", "drive", "tone" };
    static const char *const lab2[4] = { "p time", "click", "sub", "tone" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4], wsh[8];
    op1_synth_knobs_live(slot, k);
    const int16_t *w = op1_knobs_shown(0, 0, op1_synth_knobs(slot), wsh);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    int32_t lv = 0, pe = 0;
    for (int i = 0; i < OP1_VOICES; i++) {
        const b8_voice *v = (const b8_voice *)OP1_VOICE(i);
        if (v->tag == B8_TAG && b8_level[i] > lv) { lv = b8_level[i]; pe = b8_pitch[i]; }
    }
    if (pe > b8_seen + 6000) b8_age = 0; else if (b8_age < 10000) b8_age++;   /* the pitch envelope jumps: a new note */
    b8_seen = pe; b8_t++;
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    const int cx = 160, cy = 90;
    /* the floor: rings of letters running out from the speaker while the note rings, heavier with drive */
    {
        static const char *const ch[6] = { ".", "-", "o", "*", "8", "#" };
        const int32_t sub = cw_k(w[7]);
        for (int row = 0; row < 9; row++)
            for (int c = 0; c < 40; c++) {
                int x = 2 + c * 8, y = 48 + row * 6;
                int dx = x + 3 - cx, dy = (y + 3 - cy) * 34 / 10;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                int d = dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8;
                if (d < 44 || d > 158) continue;
                int32_t wv = (op1_sin((int32_t)((unsigned)(d * 356) - b8_t * 312u) & 8191) * (200 - d)) / 200;
                if (sub) wv += ((op1_sin((int32_t)((unsigned)(d * 152) - b8_t * 156u) & 8191) * (sub >> 8)) * 77) >> 14;
                wv = ((wv * (lv >> 3)) >> 12) * (4096 + (k[2] * 7373 >> 15)) >> 12;                 /* Q15 */
                if (wv < 5900) { if ((c + row * 3) % 9 == 0) cw_box(r, x + 2, y + 5, 1, 1, CW_DIM); continue; }
                if (wv > 32767) wv = 32767;
                int q = (wv * (10 + (k[2] * 14 >> 15))) >> 17;
                cw_str(r, x, y, ch[q > 5 ? 5 : q], 1, wv > 31400 && k[2] > 9800 ? CW_RED : wv > 18000 ? (k[3] > 13000 ? CW_WHITE : CW_GREY) : CW_DIM);
            }
    }
    /* the speaker: rim, surround, cone, dust cap; the cone moves with the note */
    int push = lv > 1200 ? (int)(op1_sin((int32_t)(b8_t * 1400u) & 8191) * (lv >> 9) >> 20) : 0;
    for (int q = 0; q < 5; q++) {
        static const uint8_t *const rc[5] = { CW_GREY, CW_DIM, CW_GREY, CW_DIM, CW_GREEN };
        cw_ring(r, cx, cy + (q > 2 ? push : 0), 36 - q * 6, 10 - q * 17 / 10, q < 2 ? 20 : 14, 0x500, rc[q]);
    }
    for (int i = 0; i < 8; i++) {
        int32_t a = i * 1024 + 490;
        cw_box(r, cx + (int)(41 * op1_sin((a + 2048) & 8191) >> 15) - 1, cy + (int)(12 * op1_sin(a) >> 15) - 1, 2, 2, CW_GREY);
    }
    if (pe > 27000 && cw_k(w[6]) > 1600)                                 /* the click */
        for (int i = 0; i < 8; i++) {
            int32_t a = i * 1024;
            int R = 44 + ((32767 - pe) >> 9);
            cw_str(r, cx + (int)(R * op1_sin((a + 2048) & 8191) >> 15) - 2, cy - 8 + (int)(R * op1_sin(a) >> 17) * 2, "+", 1,
                   cw_k(w[6]) > 16384 ? CW_WHITE : CW_GREY);
        }
    /* Clawd, in headphones, on the cone: thrown up by the punch, landing as it ends */
    const cw_hop hop = cw_jump(b8_age, 14 + (b8_ptime_word(w) * 26 >> 15), 5 + (k[0] * 20 >> 15));
    const int jump = hop.up;
    cw_pose p = { 0 };
    p.phones = 1;
    p.arm_l = p.arm_r = (int8_t)(hop.air ? (jump > 5 ? 2 : 1) : hop.squash ? -1 : 0);
    p.eyes = (int8_t)(hop.air || lv > 9000 ? CW_EYES_HAPPY : cw_blink(b8_t) ? CW_EYES_SHUT : CW_EYES_OPEN);
    p.squash = hop.squash;
    cw_clawd(r, cx - 24, 50 - jump + push, 4, &p);

    char val[4][16];
    if (op1_shift_held()) {
        int32_t pt = b8_ptime_word(w), i = pt >> 11, f = pt & 2047;
        cw_put(cw_num(val[0], b8_ptime_ms[i] + (((b8_ptime_ms[i + (i < 16)] - b8_ptime_ms[i]) * f) >> 11)), "ms");
        cw_pct(val[1], cw_k(w[6])); cw_pct(val[2], cw_k(w[7]));
    } else {
        cw_pct(val[0], k[0]);
        int32_t ms = b8_tab(b8_decay_ms, k[1]);
        if (ms < 1000) cw_put(cw_num(val[1], ms), "ms"); else cw_put(cw_tenths(val[1], ms / 100), "s");
        char *q = cw_put(val[2], "x"); cw_tenths(q, 15 + (k[2] * 85 >> 15));
    }
    cw_pct(val[3], k[3]);
    int16_t fill[4] = { k[0], k[1], k[2], k[3] };
    if (op1_shift_held()) { fill[0] = (int16_t)b8_ptime_word(w); fill[1] = (int16_t)cw_k(w[6]); fill[2] = (int16_t)cw_k(w[7]); }
    cw_frame_draw(r, "clawd 808 bass", op1_shift_held() ? "shift" : "sub bass", op1_shift_held() ? lab2 : lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_bass808 = { b8_screen_init, b8_screen_update };
