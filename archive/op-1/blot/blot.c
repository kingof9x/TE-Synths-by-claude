/* "clawd blot" for the original OP-1 (op1r plugin): op1r's blot, sound engine unchanged, with a Clawd screen in place of
 * its smiley. It installs next to op1r's own blot under its own name; the two sound the same.
 * Everything down to the line "screen (GUI thread)" is op1r's plugins/blot/blot.c as it stands at the commit in
 * op1r.json (only the engine symbol is renamed), with blot_dsp.S, blot_tables.h and gen_tables.py unchanged:
 * Copyright (C) 2026 pcppcp, GPL-3.0-or-later with the OP-1 firmware permission. Its own description follows.
 * The screen is Copyright (C) 2026 Callum (kingof9x) and Claude, same licence (see LICENSE and NOTICE). */
/* "blot" (BLOT) - a TB-303 style synth: saw / square into a resonant 4-pole low-pass whose stages load
 * each other, a feedback high-pass that keeps the bass under the resonance, a decaying filter envelope and accent.
 *   knob 0 (blue)  : cutoff, 30 Hz .. 15 kHz        Shift + turn: waveform, saw .. square
 *   knob 1 (green) : resonance (squelch)             Shift + turn: accent amount
 *   knob 2 (white) : envelope mod, 0 .. 5 octaves    Shift + turn: drive
 *   knob 3 (red)   : decay, 40 .. 640 ms (time constant)
 * Accent: notes with velocity >= 100 sweep the filter further (+ accent x 2 octaves), decay faster (about a third of the
 * decay knob's time, 42 .. 230 ms) and play louder.
 * Slide: the OP-1's own portamento (mono / legato play mode); the pitch increments already include the glide.
 * Filter: the TB-303 mode of Open303's TeeBeeFilter (Robin Schmidt, MIT License, (c) 2009 Robin Schmidt, rs-met.com): the
 * coefficients b0 (rational) and k (polynomial) of the cutoff, the stage updates, the 150 Hz feedback high-pass and the
 * gain g; the tables are made by gen_tables.py. Added here: a soft clip in the feedback, 32-bit states, the output stage.
 *   y0 = in - hp(k y4);  y1 += 2 b0 (y0 - y1 + y2);  y2 += b0 (y1 - 2 y2 + y3);  y3 += b0 (y2 - 2 y3 + y4);  y4 += b0 (y3 - 2 y4)
 * Cost: the oscillator is a hand-written Blackfin pass (blot_dsp.S); the ladder is C (2 multiplies per 32 x 16 bit
 * product, 4 stages + high-pass + feedback + output per sample); the envelope and the coefficients every 8 samples.
 * Copyright (C) 2026 pcppcp. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE).
 */
#include "op1_plugin.h"
#include "blot_tables.h"

typedef struct {
    uint32_t vtable;            /* +0x00 firmware-owned, never written */
    uint32_t ph;                /* oscillator phase (2^32 = one cycle) */
    int32_t  y[4];              /* ladder stages y1 .. y4, Q20 (1.0 = 2^20) */
    int32_t  env;               /* filter envelope, Q24 */
    int32_t  hp;                /* feedback high-pass state, Q20 */
    uint8_t  gate, acc;         /* key held (screen), accented note */
    uint16_t tag;               /* AC_TAG once blot has rendered this voice object (its states are blot's) */
} ac_voice_t;
typedef char ac_size_check[sizeof(ac_voice_t) <= OP1_VOICE_SIZE ? 1 : -1];

#define AC_ACCENT_VEL (100 * 258)   /* op1_voice_vel_gain of velocity 100 */
#define AC_ACCENT_TAU(t) (30 + (((t) * 5) >> 4))   /* ms: an accented note's decay follows the knob's: 42 .. 230 ms (about 55 ms at the default) */
#define AC_HP_C 693                 /* feedback high-pass, Q16: c / (1 + c), c = 2 pi 150 Hz / 88200 (OP1_VOICE_RATE) */
#define AC_R_MAX 32440              /* resonance cap, Q15 (0.99) */
#define AC_STATE_MAX (1 << 24)      /* bound for the ladder / high-pass states: 16x full scale (blot itself stays below
                                     * about 10x, all knobs up; was 128x) */
/* A voice object another engine used last still holds that engine's bytes where blot keeps its ladder and high-pass
 * states. Clamped to 128x full scale they railed the ladder for 30 .. 60 ms: the first note after switching to blot
 * was a click, then a stuck DC level (silence after R246's voice chain), then the note. So the render starts a voice
 * object from rest (ladder and high-pass 0, as in a voice blot has never used) when it lacks blot's tag or holds a
 * state beyond AC_STATE_MAX, and tags it; blot's own states carry on from note to note (legato) as before. */
#define AC_TAG 0xB107

volatile int16_t ac_level[OP1_VOICES];  /* filter envelope per voice, Q15 (screen) */

static void ac_note_on(void *self, const int16_t *params)
{
    ac_voice_t *v = (ac_voice_t *)self;
    (void)params;
    v->env = 1 << 24;           /* phase and filter run on (no click, as the 303's free-running oscillator) */
    v->gate = 1;
}
static void ac_note_off(void *self) { ((ac_voice_t *)self)->gate = 0; }

static inline int32_t clip(int32_t x, int32_t m) { return x > m ? m : (x < -m ? -m : x); }
static inline int32_t soft(int32_t x)    /* x - x^3 / 3 on +-32767: +-21845 at the ends, slope 0 there */
{
    x = clip(x, 32767);
    int32_t x2 = (x * x) >> 15;
    return x - ((((x2 * x) >> 15) * 10923) >> 15);
}
/* d c / 65536 for a 32-bit d and a 16-bit unsigned c, exact (floor), in two 16-bit products */
static inline int32_t mq16(int32_t d, uint32_t c)
{
    return (d >> 16) * (int32_t)c + (int32_t)((((uint32_t)d & 0xFFFFu) * c) >> 16);
}

/* ---- the sample loop, two passes: the oscillator (osc >> 1 into out[], blot_dsp.S or the C below), then the ladder
 * and the output stage in place (C). The coefficients per 8 samples (b0, k, g) and the gains are worked out per block.
 * bl_blk keeps blot's layout up to w: blot_dsp.S reads p, inc, out, wave, rinv, sh and w by offset. */
typedef struct {
    uint32_t p;                 /*  0 oscillator phase (in / out) */
    int32_t  y[4];              /*  4 ladder stages y1 .. y4, Q20 (in / out) */
    const int32_t *inc;         /* 20 OP1_PITCH_INC */
    int16_t *out;               /* 24 */
    int32_t  k;                 /* 28 (unused) */
    int32_t  wave;              /* 32 saw .. square, Q15 (0: the 2nd saw is skipped) */
    int32_t  cd;                /* 36 (unused) */
    int32_t  gain;              /* 40 output gain, Q15 */
    int32_t  rinv;              /* 44 polyBLEP reciprocal, 16384 .. 32768 */
    int32_t  sh;                /* 48 its shift */
    int16_t  g[16];             /* 52 (unused) */
    uint32_t w;                 /* 84 fast path (blot_dsp.S): both polyBLEP terms are 0 and the clip idle while the phase
                                 *    is >= w from a wrap; 0: no fast path (high notes) */
    int32_t  hp;                /* 88 feedback high-pass state, Q20 (in / out) */
    uint16_t b0[16];            /* 92 stage coefficient per 8 samples, Q16 */
    uint16_t kq[16];            /* 124 feedback k = kp r, Q8 */
    uint16_t gg[16];            /* 156 output gain g x drive, Q12 (<= 65535) */
} bl_blk;
#ifdef __bfin__
_Static_assert(__builtin_offsetof(bl_blk, inc) == 20 && __builtin_offsetof(bl_blk, wave) == 32 && __builtin_offsetof(bl_blk, rinv) == 44 &&
               __builtin_offsetof(bl_blk, w) == 84, "bl_blk layout (blot_dsp.S)");
#endif

/* q / di in Q15 (rinv = 2^29 / (di >> sh) of the block's first increment), capped at 32767; the operand is capped at
 * 16 bits, which changes nothing: from 65535 on the fraction is past the cap anyway (rinv >= 16384) */
static inline int32_t bl_frac(uint32_t q, int sh, uint32_t rinv)
{
    uint32_t a = q >> sh; if (a > 65535u) a = 65535u;
    uint32_t t = (a * rinv) >> 14;
    return t > 32767u ? 32767 : (int32_t)t;
}
/* a saw at phase q with both polyBLEP halves, branch-free: after a wrap + (1 - q / di)^2, before one
 * - (1 - (2^32 - q) / di)^2; away from a wrap both fractions are capped and both terms are 0 ((32768 - 32767)^2 >> 15) */
static inline int32_t bl_saw(uint32_t q, int sh, uint32_t rinv)
{
    int32_t x = (int32_t)(q ^ 0x80000000u) >> 16;                       /* (q >> 16) - 32768 */
    int32_t e = 32768 - bl_frac(q, sh, rinv), t = 32768 - bl_frac(0u - q, sh, rinv);
    x += ((e * e) >> 15) - ((t * t) >> 15);
    return clip(x, 32767);
}

#if defined(__bfin__) && !defined(BLOT_C_REF)
void bl_osc(bl_blk *b);                                                 /* blot_dsp.S */
#else
static void bl_osc(bl_blk *b)
{
    uint32_t p = b->p;
    const int32_t sh = b->sh, wave = b->wave;
    const uint32_t rinv = (uint32_t)b->rinv;
    for (int n = 0; n < OP1_BLOCK; n++) {
        p += (uint32_t)b->inc[n];
        int32_t osc = bl_saw(p, sh, rinv);
        if (wave) osc -= (bl_saw(p + 0x80000000u, sh, rinv) * wave) >> 15;   /* saw .. square */
        b->out[n] = (int16_t)(osc >> 1);                                /* +-32767 */
    }
    b->p = p;
}
#endif

/* the ladder and the output stage, in place on out[] (the oscillator's osc >> 1, +-16383; 1.0 = 32768 = 2^20 in a state) */
static void bl_ladder(bl_blk *b)
{
    int32_t y1 = b->y[0], y2 = b->y[1], y3 = b->y[2], y4 = b->y[3], hp = b->hp;
    const int32_t gain = b->gain;
    for (int j = 0; j < OP1_BLOCK / 8; j++) {
        const uint32_t c1 = b->b0[j], c2 = 2 * c1;
        const int32_t kq = b->kq[j], gg = b->gg[j];
        for (int i = 0; i < 8; i++) {
            const int n = j * 8 + i;
            /* feedback k y4 (in Q20: 16-bit units << 5), high-passed, soft clipped at +-2.0 */
            int32_t s4 = clip(y4 >> 5, 65535);
            int32_t o = ((s4 * kq) >> 3) - hp;
            hp += mq16(o, AC_HP_C);
            int32_t u = (int32_t)b->out[n] * 32 - soft(clip(o >> 6, 32767)) * 64;
            y1 += mq16(u - y1 + y2, c2);
            y2 += mq16(y1 - 2 * y2 + y3, c1);
            y3 += mq16(y2 - 2 * y3 + y4, c1);
            y4 += mq16(y3 - 2 * y4, c1);
            /* output: g y4 (the filter's 2 g y4 at half level) x drive, soft clipped */
            int32_t v = clip(y4 >> 5, 32767);
            int32_t q = soft((v * gg) >> 12);
            q = clip(q + (q >> 1), 32767);                              /* soft() peaks at +-21846: +-32769 here */
            b->out[n] = (int16_t)((q * gain) >> 15);
        }
    }
    b->y[0] = y1; b->y[1] = y2; b->y[2] = y3; b->y[3] = y4; b->hp = hp;
}

static bl_blk bl_b;                                                     /* the audio thread only, one voice at a time */

static void ac_render(void *self, int16_t *out, const int16_t *params)
{
    ac_voice_t *v = (ac_voice_t *)self;
    const int32_t *inc = OP1_PITCH_INC;
    int32_t vg = op1_voice_vel_gain(self);
    v->acc = vg >= AC_ACCENT_VEL;
    int32_t acc = v->acc ? (params[6] > 0 ? params[6] : 20000) : 0;   /* accent amount, Q15 (word 0: a new sound) */

    /* per block: cutoff / env mod in Q12 octaves, resonance, decay step, waveform, gains */
    bl_blk *b = &bl_b;
    int32_t base = (params[0] * (9 * 4096)) >> 15;                      /* 30 Hz .. 15 kHz */
    int32_t em = ((params[2] * (5 * 4096)) >> 15) + ((acc * (2 * 4096)) >> 15);
    int32_t rk = params[1] < 0 ? 0 : params[1], rd = rk >> 11, rf = rk & 2047;
    int32_t r = ac_rsk[rd] + (((ac_rsk[rd + (rd < 16)] - ac_rsk[rd]) * rf) >> 11);   /* resonance, Q15 */
    if (r > AC_R_MAX) r = AC_R_MAX;
    int32_t kd = params[3] < 0 ? 0 : params[3] >> 11, kf = params[3] < 0 ? 0 : params[3] & 2047;
    int32_t tau = ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11);
    if (v->acc) tau = AC_ACCENT_TAU(tau);
    int32_t dstep = (int32_t)(1342177280 / (882 * tau));                /* 8 / (88.2 tau) per 8 samples, Q24 */
    b->wave = params[5] > 0 ? params[5] : 0;                            /* saw .. square, Q15 */
    int32_t drive = 4096 + ((params[7] > 0 ? params[7] : 0) >> 2);      /* 1x .. 3x, Q12 */
    b->gain = 19661 + ((acc * 13106) >> 15);                            /* 0.6, accent up to 1.0 */
    uint32_t big = 0;                                                   /* a state blot never reaches: not blot's */
    for (int i = 0; i < 4; i++) big |= (uint32_t)v->y[i] + (uint32_t)AC_STATE_MAX > 2u * AC_STATE_MAX;
    big |= (uint32_t)v->hp + (uint32_t)AC_STATE_MAX > 2u * AC_STATE_MAX;
    if (v->tag != AC_TAG || big) {                                      /* another engine's bytes: start at rest */
        v->y[0] = v->y[1] = v->y[2] = v->y[3] = 0; v->hp = 0; v->tag = AC_TAG;
    }
    b->hp = clip(v->hp, AC_STATE_MAX);

    /* polyBLEP fraction t = p / inc in Q15 without a per-sample division: rinv from this block's first inc */
    uint32_t inc0 = (uint32_t)inc[0] < 16384u ? 16384u : (uint32_t)inc[0];
    int sh = 0;
    while ((inc0 >> sh) >= 32768u) sh++;
    b->sh = sh;
    b->rinv = (int32_t)((1u << 29) / (inc0 >> sh));                     /* 16384 .. 32768 */
    /* from w = 2 inc0 away from a wrap frac() is capped (q >> sh >= 2 m, m = inc0 >> sh: (q >> sh) rinv >= 2m (2^29 / m
     * - 1) >= 2^30 - 2^16, >> 14 > 32767; or the 65535 cap: >= 65535); w >= 65536: x = -32768 only for q < 65536 */
    b->w = inc0 < (1u << 28) ? (2 * inc0 > 65536u ? 2 * inc0 : 65536u) : 0;

    /* the voice object keeps the previous engine's bytes (note_on keeps the filter for legato): clamp the states to
     * their range, else the ladder runs away */
    b->p = v->ph;
    for (int i = 0; i < 4; i++) b->y[i] = clip(v->y[i], AC_STATE_MAX);
    int32_t env = v->env < 0 ? 0 : (v->env > (1 << 24) ? 1 << 24 : v->env);
    for (int j = 0; j < OP1_BLOCK / 8; j++) {                           /* envelope and coefficients every 8 samples */
        env -= (env >> 12) * (dstep >> 4) >> 8;
        int32_t o = base + ((env >> 9) * em >> 15);                     /* env Q15 x em (<= 7 octaves) */
        if (o > (AC_G_N - 1) * 512 - 1) o = (AC_G_N - 1) * 512 - 1;
        int32_t i = o >> 9, f = o & 511;
        int32_t kp = ac_kp[i] + (((ac_kp[i + 1] - ac_kp[i]) * f) >> 9);     /* Q8 */
        b->b0[j] = (uint16_t)(ac_b0[i] + (((ac_b0[i + 1] - ac_b0[i]) * f) >> 9));
        b->kq[j] = (uint16_t)((kp * r) >> 15);                          /* k = kp r */
        int32_t g = (kp * 15421) >> 14;                                 /* kp / 17, Q12 */
        g = (((g - 4096) * r) >> 15) + 4096;                            /* (g - 1) r + 1 */
        g = (g * (32768 + r)) >> 15;                                    /* x (1 + r) */
        g = (g * drive) >> 12;
        b->gg[j] = (uint16_t)(g > 65535 ? 65535 : g);
    }
    b->inc = inc; b->out = out;
    bl_osc(b);
    bl_ladder(b);
    v->ph = b->p; for (int i = 0; i < 4; i++) v->y[i] = b->y[i];
    v->hp = b->hp;
    v->env = env;
    unsigned vi = (unsigned)op1_voice_index(self);
    if (vi < OP1_VOICES) ac_level[vi] = (int16_t)(env >> 9);          /* (a voice object outside the 6: no screen) */
}

const op1_engine_t ENGINE_clawdblot = { ac_note_on, ac_render, ac_note_off,
                                    { OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_SHIFT, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * An ink blot in letters, mirrored like a folded page, and Clawd in a beret painting it. Cutoff (blue) makes the
 * blot bigger and each note swells it by env mod (white) for as long as the decay (red); resonance (green) deepens
 * its lobes; the wave (Shift + blue) bends the lobes from saw teeth to square ones; drive (Shift + white) makes the
 * ink heavier; an accented note turns the middle red. Clawd dabs the brush on every note. */
#include "../../common/clawd.h"
static uint32_t bl_t, bl_dab_at = 0x80000000u;
static int32_t bl_seen;

static void ac_screen_init(void *scr) { (void)scr; }
static int bl_floor(int x, int y) { (void)x; return y > 101 ? 3 : y > 95 ? 2 : 1; }

static void ac_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "cutoff", "reso", "env mod", "decay" };
    static const char *const lab2[4] = { "wave", "accent", "drive", "decay" };
    static const char *const ramp[4] = { ".", ":", "*", "o" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4], wsh[8];
    op1_synth_knobs_live(slot, k);
    const int16_t *w = op1_knobs_shown(0, 0, op1_synth_knobs(slot), wsh);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    const int32_t wave = cw_k(w[5]), accent = w[6] > 0 ? w[6] : 20000, drive = cw_k(w[7]);
    int32_t lv = 0, acc = 0;
    for (int i = 0; i < OP1_VOICES; i++) {
        const ac_voice_t *v = (const ac_voice_t *)OP1_VOICE(i);
        if (v->tag == AC_TAG && ac_level[i] > lv) { lv = ac_level[i]; acc = v->acc; }
    }
    bl_t++;
    if (lv > bl_seen + 8192) bl_dab_at = bl_t;                           /* the envelope jumps: a new note */
    bl_seen = lv;
    const int dab = bl_t - bl_dab_at < 7;
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    const int cx = 204, cy = 58;
    cw_halftone(r, 4, 92, 320, 106, 6, bl_floor);
    /* the ink: its edge is base x (1 + lobes), in 1/16 px */
    const int32_t base = 21 * 16 + (k[0] * 19 >> 11) + ((((lv * k[2]) >> 15) * (acc ? 27 : 21)) >> 11);
    const int32_t dp = 3932 + (k[1] >> 1);                              /* 0.12 .. 0.62, Q15 */
    for (int row = 0; row < 12; row++)
        for (int c = 0; c < 32; c++) {
            const int x = cx - 96 + c * 6, y = 22 + row * 6, mc = c < 16 ? 31 - c : c;      /* mirrored for the random parts */
            int dx = x + 3 - cx, dy = (y + 3 - cy) * 5 / 4;
            if (dx < 0) dx = -dx;
            /* the angle from straight up, 0 .. 32767 at straight down (the right half; the left mirrors it) */
            const int ay = dy < 0 ? -dy : dy;
            int32_t at = dx >= ay ? (dx ? ay * 4096 / dx : 0) : 8192 - dx * 4096 / ay;       /* 0 .. 8192: 0 .. 90 degrees */
            int32_t a = dy < 0 ? 16384 - at * 2 : 16384 + at * 2;
            const int32_t u = ((a * 7 / 2 + 4915) & 32767), saw = 32767 - 2 * u, sq = u < 16384 ? 32767 : -32767;
            const int32_t lobe = saw + (((sq - saw) * (wave >> 3)) >> 12);
            const int32_t R = (base * (32768 + (((dp * lobe) >> 15) * 4 / 5) + (op1_sin(((a >> 1) + 1638) & 8191) / 10))) >> 15;
            const int ex = dx * 10, ey = (dy < 0 ? -dy : dy) * 16;                            /* dx x 0.62, in 1/16 px */
            const int32_t d = (ex > ey ? ex + ey * 3 / 8 : ey + ex * 3 / 8) * 1024 / (R > 16 ? R : 16);   /* 1024 = the edge */
            if (d < 1024) {
                int q = (((1024 - d) * (32 + (drive * 50 >> 15))) / 1024 + (int)(cw_hash((unsigned)mc, (unsigned)row) * 11 >> 8)) / 10;
                const int red = acc && lv > 9000 && d < 100 + (accent * 430 >> 15);
                if (q >= 5) cw_box(r, x, y + 1, 5, 5, red ? CW_RED : CW_BLUE);       /* the heaviest ink: solid, one box each */
                else if (q == 4) cw_box(r, x + 1, y + 1, 3, 5, red ? CW_RED : CW_BLUE);
                else cw_str(r, x, y, ramp[q < 0 ? 0 : q], 1, red ? CW_RED : CW_BLUE);
            } else if (d < 1536 && cw_hash((unsigned)mc, (unsigned)row + 40u) < 23)
                cw_str(r, x, y, cw_hash((unsigned)mc, (unsigned)row) < 128 ? "." : "o", 1, CW_BLUE);
        }
    for (int y = 22; y < 104; y += 6) cw_box(r, cx, y, 1, 3, CW_DIM);  /* the fold */
    /* Clawd painting it: a beret, a brush in the raised hand, paint on the feet */
    {
        const int x = 30 + (dab ? 4 : 0), y = 62;
        cw_pose p = { 0 };
        p.arm_r = CW_NO_ARM;
        p.look = 1;
        p.eyes = (int8_t)(cw_blink(bl_t + 54) ? CW_EYES_SHUT : CW_EYES_OPEN);
        p.squash = (int8_t)(dab ? 2 : 0);
        p.lean = (int8_t)(dab ? 1 : 0);
        cw_clawd(r, x, y, 4, &p);
        cw_box(r, x + 48, y + 16, 4, 8, CW_CLAWD); cw_box(r, x + 52, y + 12, 4, 8, CW_CLAWD);
        for (int i = 0; i < 8; i++) cw_box(r, x + 49 + i * 3, y + 19 - i * 3, 3, 3, CW_GREEN);
        cw_box(r, x + 72, y - 8, 5, 5, CW_GREY); cw_box(r, x + 76, y - 14, 6, 7, CW_BLUE); cw_box(r, x + 80, y - 17, 4, 4, CW_BLUE);
        cw_box(r, x + 12, y - 6, 24, 6, CW_GREY); cw_box(r, x + 8, y - 2, 32, 3, CW_GREY); cw_box(r, x + 22, y - 8, 4, 2, CW_GREY);
        cw_box(r, x + 2, y + 26, 4, 4, CW_BLUE); cw_box(r, x + 36, y + 24, 2, 4, CW_BLUE);
    }

    char val[4][16];
    int16_t fill[4] = { k[0], k[1], k[2], k[3] };
    if (op1_shift_held()) {
        if (wave < 328) cw_put(val[0], "saw"); else if (wave > 32440) cw_put(val[0], "square"); else cw_pct(val[0], wave);
        cw_pct(val[1], accent);
        cw_tenths(cw_put(val[2], "x"), 10 + (drive * 20 >> 15));
        fill[0] = (int16_t)wave; fill[1] = (int16_t)accent; fill[2] = (int16_t)drive;
    } else {
        int32_t o = k[0] * 9, oi = o >> 15, of = o & 32767;              /* 30 Hz x 2^(9 k), as blot shows it */
        int32_t hz = (30 << oi) * (32768 + (int32_t)(((int64_t)of * (21529 + (11239 * of >> 15))) >> 15)) >> 15;
        if (hz < 1000) cw_put(cw_num(val[0], hz), "hz"); else cw_put(cw_tenths(val[0], hz / 100), "khz");
        cw_pct(val[1], k[1]); cw_pct(val[2], k[2]);
    }
    int32_t kd = k[3] >> 11, kf = k[3] & 2047;
    cw_put(cw_num(val[3], ac_tau_ms[kd] + (((ac_tau_ms[kd + (kd < 16)] - ac_tau_ms[kd]) * kf) >> 11)), "ms");
    cw_frame_draw(r, "blot", op1_shift_held() ? "shift" : "squelch", op1_shift_held() ? lab2 : lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_clawdblot = { ac_screen_init, ac_screen_update };
