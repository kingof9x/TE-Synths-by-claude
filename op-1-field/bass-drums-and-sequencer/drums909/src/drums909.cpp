// drums909: an original, fully synthesized drum engine in the style of a classic mid-80s analogue/hybrid drum
// machine, for open-field's base 63 "drum engine that sounds" (docs/drum-engine.md). MIT licence, see NOTICE.
// No samples: every sound is made from oscillators, noise, envelopes and filters, written from scratch.
//
// What the owner meets: `909 drums` in the drum engine list (shift + T1 on a drum sound playing the drum sampler).
// Each of the 24 keys plays one drum (see KIT below), the same drum on the same key as on the original OP-1 and the
// OP-XY. Each key has its own tune, decay and tone, each kind of drum its own snap, and there are five presets:
// common/drumpanel.h says where they live and which knob turns what. Gain and pan are the drum sampler's own. Velocity
// is the accent: harder notes are louder and brighter. Closed hats cut open hats on the same drum sound.
// T1 shows Clawd as the DJ of a warehouse that moves with the strikes, with the last struck key's drum name and its
// tune, decay, tone and snap.
//
// Audio-thread rules (docs/level-9.md): no float, no 64-bit multiply, no division, no calls (everything the render
// uses is forced inline), no logging, under 1 KiB of stack. Shared with the frame function only through single words.

#include "build_r6e_card.h"
#include "drums909_tables.h"
#include "clawd.h"
#include "drumpanel.h"

typedef unsigned int u32;
typedef unsigned char u8;

#ifdef _MSC_VER                                     // the host test (test/), built by the PC's compiler
#define INLINE static __forceinline
#else
#define INLINE static inline __attribute__((always_inline))
#endif

extern "C" const Op1fCard op1f_card_clawd_909_drums OP1F_NAMED("op1f_card_clawd_909_drums");

enum { FRAMES = 128, SUB = 32, SUBS = FRAMES / SUB, KEYS = 24, ASK = 0, FRAME_LEVEL_4 = 40, SLOTS = 8 };
enum { KICK, SNARE, RIM, CLAP, TOM, METAL };
enum { F_ACCENT = 1, F_CHOKER = 2, F_CHOKED = 4 };          // per-drum flags

// A pitch step a frame at 88,200 frames a second, a whole cycle 2^32 (folded by the compiler: no float at run time).
#define STEP(hz) ((u32)((hz) * 4294967296.0 / 88200.0))
// A 16 x 16 bit multiply, which the Blackfin does in one instruction. Both sides must fit in a short.
#define MUL16(a, b) ((int)(short)(a) * (int)(short)(b))

// ---------------------------------------------------------------------------------------------------- the kit

struct Drum {
    char name[14];
    u8 family, flags;
    u8 amp_i, b_i, c_i;      // envelope half-lives as DECAY_Q16 indexes: amp, second (pitch/noise/burst), third
    u8 cut;                  // filter cutoff as a CUTOFF_Q15 index
    short q;                 // filter damping, Q15 (lower rings more)
    short lvl_a, lvl_b;      // the two parts' levels, Q15
    short lvl_c;             // a third part (click, bandpass mix), Q15
    u32 inc_a, inc_b;        // oscillator steps (metal: inc_a is the cluster's scale, Q12)
    u32 sweep;               // extra step at the start of a pitch sweep (kick, tom); for snare the drop
    u32 gap;                 // clap: frames between bursts
};

// Six metallic square oscillators, inharmonic on purpose (our own set), times each drum's scale.
static const u32 METAL_HZ[6] = {STEP(263.0), STEP(400.0), STEP(474.0), STEP(587.0), STEP(711.0), STEP(845.0)};

#define Q(x) ((short)((x) * 32767.0))
#define SCALE(x) ((u32)((x) * 4096.0))

static const Drum KIT[KEYS] = {
//    name            family  flags      amp b   c   cut q        lvl_a  lvl_b  lvl_c  inc_a        inc_b        sweep                gap
    {"kick",          KICK,   0,         65, 44, 14, 0,  0,       18000, 0,     5000,  STEP(52.0),  0,           STEP(158.0),         0},     // 1
    {"long kick",     KICK,   0,         74, 48, 14, 0,  0,       18000, 0,     4500,  STEP(48.0),  0,           STEP(142.0),         0},     // 2
    {"snare",         SNARE,  0,         54, 60, 40, 52, Q(0.7),  11000, 9000,  0,     STEP(185.0), STEP(330.0), STEP(40.0),          0},     // 3
    {"rim shot",      RIM,    0,         31, 0,  12, 50, Q(0.6),  29000, 0,     6000,  STEP(480.0), STEP(1650.0),0,                   0},     // 4
    {"bright snare",  SNARE,  0,         54, 65, 40, 55, Q(0.7),  9000,  11300, 0,     STEP(190.0), STEP(340.0), STEP(40.0),          0},     // 5
    {"clap",          CLAP,   0,         60, 24, 0,  38, Q(0.45), 22000, 30000, 0,     0,           0,           0,                   950},   // 6
    {"low tom",       TOM,    0,         72, 50, 44, 45, Q(0.9),  17000, 3500,  0,     STEP(95.0),  0,           STEP(38.0),          0},     // 7
    {"closed hat",    METAL,  F_CHOKER,  44, 0,  0,  62, Q(0.7),  9000,  7000,  Q(0.5),SCALE(1.5),  0,           0,                   0},     // 8
    {"mid tom",       TOM,    0,         70, 50, 44, 49, Q(0.9),  17000, 3500,  0,     STEP(140.0), 0,           STEP(56.0),          0},     // 9
    {"open hat",      METAL,  F_CHOKED,  71, 0,  0,  62, Q(0.7),  9000,  7000,  Q(0.5),SCALE(1.5),  0,           0,                   0},     // 10
    {"high tom",      TOM,    0,         67, 49, 43, 53, Q(0.9),  17000, 3500,  0,     STEP(205.0), 0,           STEP(82.0),          0},     // 11
    {"crash",         METAL,  0,         86, 0,  0,  56, Q(0.8),  6000,  10500, Q(0.3),SCALE(1.15), 0,           0,                   0},     // 12
    {"soft kick",     KICK,   0,         68, 48, 14, 0,  0,       19000, 0,     1200,  STEP(42.0),  0,           STEP(70.0),          0},     // 13
    {"ride",          METAL,  0,         82, 0,  0,  58, Q(0.6),  18000, 5000,  Q(0.8),SCALE(1.25), 0,           0,                   0},     // 14
    {"low snare",     SNARE,  0,         57, 63, 40, 49, Q(0.7),  11000, 9000,  0,     STEP(155.0), STEP(280.0), STEP(40.0),          0},     // 15
    {"short rim",     RIM,    0,         26, 0,  10, 54, Q(0.6),  29000, 0,     6000,  STEP(700.0), STEP(2100.0),0,                   0},     // 16
    {"ghost snare",   SNARE,  0,         46, 50, 36, 56, Q(0.7),  6500, 8000,  0,     STEP(220.0), STEP(392.0), STEP(50.0),          0},      // 17
    {"short clap",    CLAP,   0,         50, 22, 0,  38, Q(0.45), 22000, 30000, 0,     0,           0,           0,                   700},   // 18
    {"hard kick",     KICK,   F_ACCENT,  63, 42, 16, 0,  0,       18500, 0,     8500,  STEP(54.0),  0,           STEP(206.0),         0},     // 19
    {"pedal hat",     METAL,  F_CHOKER,  38, 0,  0,  63, Q(0.7),  8000,  6500,  Q(0.4),SCALE(1.5),  0,           0,                   0},     // 20
    {"floor tom",     TOM,    0,         75, 51, 45, 42, Q(0.9),  17000, 3500,  0,     STEP(72.0),  0,           STEP(29.0),          0},     // 21
    {"long open hat", METAL,  F_CHOKED,  78, 0,  0,  62, Q(0.7),  9000,  7000,  Q(0.5),SCALE(1.5),  0,           0,                   0},     // 22
    {"ride bell",     METAL,  0,         84, 0,  0,  50, Q(0.5),  17000, 2000,  Q(1.0),SCALE(0.85), 0,           0,                   0},     // 23
    {"short crash",   METAL,  0,         74, 0,  0,  56, Q(0.8),  6000,  10500, Q(0.3),SCALE(1.15), 0,           0,                   0},     // 24
};

// Each key's kind of drum: what its snap knob sets, and where a preset's values go.
enum { G_KICK, G_SNARE, G_CLAP, G_RIM, G_TOM, G_HAT, G_CRASH, G_RIDE, GROUPS };
static const u8 GROUP[KEYS] = {G_KICK, G_KICK, G_SNARE, G_RIM, G_SNARE, G_CLAP, G_TOM, G_HAT, G_TOM, G_HAT, G_TOM, G_CRASH,
                               G_KICK, G_RIDE, G_SNARE, G_RIM, G_SNARE, G_CLAP, G_KICK, G_HAT, G_TOM, G_HAT, G_RIDE, G_CRASH};

// The five presets, by kind of drum:       kick snr clap rim tom hat crsh ride
static const panel::Preset PRESETS[panel::PRESETS] = {
    {"classic",   0,  {50, 50, 50, 50, 50, 50, 50, 50}, {50, 50, 50, 50, 50, 50, 50, 50}, {50, 50, 50, 50, 50, 50, 50, 50}},
    {"warehouse", -2, {66, 58, 66, 50, 62, 54, 60, 54}, {44, 46, 48, 50, 44, 56, 54, 54}, {68, 62, 64, 56, 58, 54, 52, 54}},
    {"tight",     1,  {32, 34, 30, 40, 32, 34, 30, 34}, {56, 58, 56, 56, 54, 60, 56, 58}, {72, 60, 42, 62, 62, 60, 52, 58}},
    {"rave",      3,  {48, 56, 60, 52, 56, 46, 56, 50}, {68, 66, 64, 62, 70, 66, 64, 64}, {84, 78, 74, 70, 72, 66, 64, 66}},
    {"dub",       -4, {58, 44, 64, 46, 66, 42, 58, 46}, {30, 32, 30, 36, 34, 30, 30, 32}, {30, 42, 60, 40, 40, 34, 34, 36}},
};
static const panel::Kit PANEL = {&op1f_card_clawd_909_drums, PRESETS, GROUP, GROUPS};

// ---------------------------------------------------------------------------------------------------- a voice

struct Env { u32 level; int cur, d, tgt; };  // level Q31; cur Q15, moved by d each frame from tgt toward the next one

struct Voice {
    u32 sounding, drum, family, t, cutting, choke_seen, blocks, seed;
    u32 ph[6], inc[6];
    u32 sweep, burst_next, bursts;
    Env a, b, c;
    int lo, bd, last;
    int acc, amp;
};
enum { VOICE_BYTES = 256 };
static_assert(sizeof(Voice) <= VOICE_BYTES, "the memory the recipe declares a voice");

// Shared with the frame function and between voices, all single words, all on the audio thread except the page's reads.
static volatile u32 g_chokes[SLOTS];          // count of closed-hat strikes on each drum sound
static volatile u32 g_page_key[SLOTS];        // last key struck on each drum sound, plus one (0: none yet)
static volatile int g_page_pitch[SLOTS];      // its pitch word at that time

// The last strikes on each drum sound, for the page: how many there were, and the last eight's keys.
static volatile u32 strike_count[SLOTS];
static volatile u8 strike_key[SLOTS][8];

INLINE int sine(u32 phase) {                  // a parabola sine, about -32767 to 32767
    int x = (int)phase >> 17;                 // -16384 .. 16383
    int a = x < 0 ? -x : x;
    int y = MUL16(x, 16384 - a) >> 11;
    return y > 32767 ? 32767 : y;
}

INLINE int tri(u32 phase) {                   // a triangle, -32768 .. 32766
    int x = (int)phase >> 16;
    int a = x < 0 ? -x : x;
    return (a << 1) - 32768;
}

INLINE int noise(u32* seed) {                 // 32-bit xorshift, -16384 .. 16383
    u32 s = *seed;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    *seed = s;
    return (int)s >> 17;
}

INLINE int clamp15(int x) { return x > 32767 ? 32767 : x < -32767 ? -32767 : x; }
INLINE int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

INLINE void env_start(Env* e) { e->level = 0x7fff0000u; e->cur = e->tgt = 32767; e->d = 0; }
INLINE void env_step(Env* e, u32 coef) {      // the next 32 frames: ramp from the last step's level toward the next
    u32 lv = (e->level >> 16) * coef;
    e->level = lv;
    e->cur = e->tgt;                          // exact: no rounding error builds up
    e->tgt = (int)(lv >> 16);
    int diff = e->tgt - e->cur;
    e->d = (diff + (diff < 0 ? 31 : 0)) >> 5; // toward zero: never past the target
}
INLINE u32 tuned(u32 inc, u32 step) { return (inc >> 8) * (step >> 19); }   // step 2^27: unchanged

INLINE void begin(Voice* v, const Op1fDrumVoiceBlock* now) {
    u32 key = now->key < (u32)KEYS ? now->key : (u32)KEYS - 1u;
    const Drum* d = &KIT[key];
    u32 step = now->step ? now->step : (1u << 27);
    if (step < (1u << 25)) step = 1u << 25;   // two octaves down at most
    if (step > (1u << 29)) step = 1u << 29;   // two octaves up at most
    u32 count;
    const int* more = op1f_more_of_drum_voice(now, &count);
    if (more && count > (u32)panel::TUNE) step = panel::tuned(step, more[panel::TUNE]);
    v->sounding = 1;
    v->drum = key;
    v->family = d->family;
    v->t = 0;
    v->cutting = 0;
    v->blocks = 0;
    v->seed = 0x9e3779b9u ^ (key * 0x85ebca6bu) ^ ((u32)now->voice << 7);
    v->lo = v->bd = v->last = 0;
    for (u32 i = 0; i < 6u; ++i) v->ph[i] = 0;
    int acc = now->velocity >> 16;            // 0 .. about 32,512
    if (acc <= 0 || acc > 32767) acc = 32767;
    v->amp = 13107 + (MUL16(acc >> 1, 19660) >> 14);   // 0.4 .. 1.0 of full: the accent's loudness
    if (d->flags & F_ACCENT) acc = 32767;       // accented keys: always the brightest, loudness still from velocity
    v->acc = acc;
    v->inc[0] = tuned(d->inc_a, step);
    v->inc[1] = tuned(d->inc_b, step);
    v->sweep = tuned(d->sweep, step);
    if (d->family == METAL) {
        for (u32 i = 0; i < 6u; ++i) v->inc[i] = tuned((METAL_HZ[i] >> 12) * d->inc_a, step);
    }
    v->bursts = 0;
    v->burst_next = 0;
    env_start(&v->a);
    env_start(&v->b);
    env_start(&v->c);
    if (d->family == CLAP) {                  // the tail waits for the bursts; the first burst is now
        v->a.level = 0; v->a.cur = v->a.tgt = 0;
        v->bursts = 1;
        v->burst_next = d->gap;
    }
    if (d->flags & F_CHOKER) g_chokes[now->slot & 7u] = g_chokes[now->slot & 7u] + 1u;
    v->choke_seen = g_chokes[now->slot & 7u];
    if (now->values) g_page_pitch[now->slot & 7u] = now->values[0];
    g_page_key[now->slot & 7u] = key + 1u;
    strike_key[now->slot & 7u][strike_count[now->slot & 7u] & 7u] = (u8)key;
    strike_count[now->slot & 7u] = strike_count[now->slot & 7u] + 1u;
}

// A level (0 .. 32767) as an offset: -16 .. 15 table steps around the designed sound (the middle).
INLINE int knob_steps(int level) { return ((level >> 7) - 128) >> 3; }

extern "C" unsigned drums909_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("drums909_render");
extern "C" unsigned drums909_render(const Op1fDrumVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (v == 0 || now->bytes < sizeof(Op1fDrumVoiceBlock) || now->frames != (u32)FRAMES) {
        u32 n = now->frames <= (u32)FRAMES ? now->frames * 2u : (u32)FRAMES * 2u;
        for (u32 k = 0; k < n; ++k) out[k] = 0;
        return 0;
    }
    if (now->events & (u32)OP1F_VOICE_FRESH) v->sounding = 0;
    // `begin` and every helper are forced inline: render makes no call (the build script checks the disassembly).
    if (now->events & (u32)OP1F_VOICE_BEGINS) begin(v, now);
    if (now->events & (u32)OP1F_VOICE_CUT) v->cutting = 1;
    if (!v->sounding) {
        for (u32 k = 0; k < (u32)FRAMES * 2u; ++k) out[k] = 0;
        return 0;
    }
    const Drum* d = &KIT[v->drum];
    u32 slot = now->slot & 7u;
    if ((d->flags & F_CHOKED) && v->blocks > 0 && g_chokes[slot] != v->choke_seen) v->cutting = 1;
    v->blocks++;

    // The key's settings this block (with its LFO applied).
    static const int MIDDLE[8] = {0, 0x40000000, 0x40000000, 0, 0, 0x40000000, 0x40000000, 0x40000000};
    const int* w = now->values ? now->values : MIDDLE;
    if (now->values && g_page_key[slot] == v->drum + 1u) g_page_pitch[slot] = w[0];   // the page follows the key while it sounds
    int l_decay = 16384, l_tone = 16384, snap = 16384;            // Q14: 16384 = as designed
    u32 count;
    const int* more = op1f_more_of_drum_voice(now, &count);
    if (more && count >= (u32)panel::SNAP + GROUPS) {
        l_decay = panel::level(more[panel::DECAY + v->drum]);
        l_tone = panel::level(more[panel::TONE + v->drum]);
        snap = panel::level(more[panel::SNAP + GROUP[v->drum]]);
    }
    int semis = w[0] >> 25;                                       // the key's pitch in semitones
    int decay = knob_steps(l_decay);
    int tone = knob_steps(l_tone);
    int gain = (w[7] >> 16) < 0 ? 0 : (w[7] >> 16);               // Q14: 16384 = unity
    int pan = (w[5] >> 16) < 0 ? 0 : (w[5] >> 16);
    int pl = clampi((32767 - pan) << 1, 0, 32767);
    int pr = clampi(pan << 1, 0, 32767);
    int gl = MUL16(gain, pl) >> 15;                               // Q14
    int gr = MUL16(gain, pr) >> 15;
    int acc = v->acc;
    int bright = (acc >> 12) - 4;                                 // accent: -4 .. +3 filter steps (half an octave)

    // Envelope speeds.
    u32 ca = DECAY_Q16[clampi((int)d->amp_i + decay, 0, 127)];
    u32 cb = DECAY_Q16[clampi((int)d->b_i + (v->family == SNARE ? decay : 0), 0, 127)];
    u32 cc = DECAY_Q16[d->c_i];
    if (v->cutting) { ca = DECAY_Q16[8]; cb = DECAY_Q16[8]; cc = DECAY_Q16[8]; }   // gone within a block or two

    // Filter.
    int cut = (int)d->cut + tone + bright;
    if (v->family == CLAP || v->family == METAL) cut += (semis * 171) >> 8;      // two thirds of a step a semitone
    int f = CUTOFF_Q15[clampi(cut, 0, 95)];
    int q = d->q;

    // Levels this block, Q15, with the accent's loudness.
    int la = MUL16(d->lvl_a >> 1, v->amp) >> 14;
    int lb = MUL16(d->lvl_b >> 1, v->amp) >> 14;
    int lc = MUL16(d->lvl_c >> 1, v->amp) >> 14;
    switch (v->family) {                                          // snap scales one part of each drum
        case KICK: case RIM: lc = clamp15(MUL16(lc >> 1, snap >> 1) >> 12); lc = clamp15(MUL16(lc, 16384 + (acc >> 1)) >> 14); break;
        case SNARE: case TOM: lb = clamp15(MUL16(lb >> 1, snap >> 1) >> 12); break;
        case CLAP: lb = clamp15(MUL16(lb >> 1, snap >> 1) >> 12); break;
        default: la = clamp15(MUL16(la >> 1, snap >> 1) >> 12); break;    // metal: the oscillators' share
    }
    int sweep_hi = (int)(v->sweep >> 15);
    if (v->family == KICK) {                                      // tone: sweep depth, 0 .. 2x; accent adds a little
        int depth = clampi(16384 + (tone << 10) + (acc >> 4), 0, 32767);
        sweep_hi = MUL16(sweep_hi, depth) >> 14;
    }
    int bp_mix = d->lvl_c;                                        // metal: how much of the bandpass is mixed in

    u32 alive = 0;
    int* o = out;
    for (u32 sb = 0; sb < (u32)SUBS; ++sb) {
        if (v->family == CLAP && v->bursts && v->t >= v->burst_next) {   // the next burst, then the tail
            if (v->bursts < 3u) { env_start(&v->b); v->burst_next += d->gap; v->bursts++; }
            else { env_start(&v->b); env_start(&v->a); v->a.cur = v->a.tgt = 0; v->bursts = 0; }   // the tail swells in
        }
        env_step(&v->a, ca);
        env_step(&v->b, cb);
        env_step(&v->c, cc);
        int ea = v->a.cur, eb = v->b.cur, ec = v->c.cur;
        int da = v->a.d, db = v->b.d, dc = v->c.d;
        int lo = v->lo, bd = v->bd, last = v->last;
        u32 seed = v->seed;
        switch (v->family) {
            case KICK: {
                u32 ph = v->ph[0], base = v->inc[0];
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    ph += base + (u32)MUL16(sweep_hi, eb);
                    int s = sine(ph);
                    int n = noise(&seed);
                    int click = (n - last); last = n;                 // the noise's high end
                    int y = (MUL16(MUL16(s, ea) >> 15, la) >> 15) + (MUL16(MUL16(click, ec) >> 15, lc) >> 15);
                    y = clamp15(y);
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da; eb += db; ec += dc;
                }
                v->ph[0] = ph;
                break;
            }
            case SNARE: {
                u32 p0 = v->ph[0], p1 = v->ph[1], i0 = v->inc[0], i1 = v->inc[1];
                int sw = sweep_hi;
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    u32 bend = (u32)MUL16(sw, ec);
                    p0 += i0 + bend;
                    p1 += i1 + bend + (bend >> 1);
                    int body = (sine(p0) >> 1) + ((tri(p1) >> 2) + (tri(p1) >> 3));
                    int n = noise(&seed);
                    lo += MUL16(f, bd) >> 15;                         // state-variable filter: highpass the noise
                    int hp = n - lo - (MUL16(q, bd) >> 15);
                    bd = clamp15(bd + (MUL16(f, clamp15(hp)) >> 15));
                    int y = (MUL16(MUL16(body, ea) >> 15, la) >> 15) + (MUL16(MUL16(clamp15(hp), eb) >> 15, lb) >> 14);
                    y = clamp15(y);
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da; eb += db; ec += dc;
                }
                v->ph[0] = p0; v->ph[1] = p1;
                break;
            }
            case RIM: {
                u32 p0 = v->ph[0], p1 = v->ph[1], i0 = v->inc[0], i1 = v->inc[1];
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    p0 += i0; p1 += i1;
                    int in = (int)(((p0 >> 31) + (p1 >> 31)) * 8192u) - 8192;   // two squares, -8192 .. 8192
                    int n = noise(&seed);
                    int click = MUL16(n - last, ec) >> 15; last = n;
                    lo += MUL16(f, bd) >> 15;                         // highpass: the rim's knock without the body
                    int hp = clamp15(in - lo - (MUL16(q, bd) >> 15));
                    bd = clamp15(bd + (MUL16(f, hp) >> 15));
                    int y = (MUL16(MUL16(hp, ea) >> 15, la) >> 14) + (MUL16(click, lc) >> 15);
                    y = clamp15(y);
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da; eb += db; ec += dc;
                }
                v->ph[0] = p0; v->ph[1] = p1;
                break;
            }
            case CLAP: {
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    int n = noise(&seed) >> 1;
                    lo += MUL16(f, bd) >> 15;                         // bandpass the noise
                    int hp = clamp15(n - lo - (MUL16(q, bd) >> 15));
                    bd = clamp15(bd + (MUL16(f, hp) >> 15));
                    int env = (MUL16(eb, lb) >> 15) + (MUL16(ea, la) >> 15);   // bursts over the tail
                    int y = clamp15(MUL16(bd, clamp15(env)) >> 13);
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da; eb += db; ec += dc;
                }
                break;
            }
            case TOM: {
                u32 ph = v->ph[0], base = v->inc[0];
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    ph += base + (u32)MUL16(sweep_hi, eb);
                    int s = sine(ph);
                    int n = noise(&seed);
                    lo += MUL16(f, bd) >> 15;                         // lowpass the noise: the skin's rustle
                    int hp = clamp15(n - lo - (MUL16(q, bd) >> 15));
                    bd = clamp15(bd + (MUL16(f, hp) >> 15));
                    int y = (MUL16(MUL16(s, ea) >> 15, la) >> 15) + (MUL16(MUL16(clamp15(lo), ec) >> 15, lb) >> 14);
                    y = clamp15(y);
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da; eb += db; ec += dc;
                }
                v->ph[0] = ph;
                lo = clamp15(lo);
                break;
            }
            default: {                                                // METAL: hats, crash, ride
                u32 p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], p4 = v->ph[4], p5 = v->ph[5];
                u32 i0 = v->inc[0], i1 = v->inc[1], i2 = v->inc[2], i3 = v->inc[3], i4 = v->inc[4], i5 = v->inc[5];
                for (u32 k = 0; k < (u32)SUB; ++k) {
                    p0 += i0; p1 += i1; p2 += i2; p3 += i3; p4 += i4; p5 += i5;
                    u32 count = (p0 >> 31) + (p1 >> 31) + (p2 >> 31) + (p3 >> 31) + (p4 >> 31) + (p5 >> 31);
                    int metal = (int)(count * 5461u) - 16383;          // six squares summed, -16383 .. 16383
                    int n = noise(&seed);
                    int in = (MUL16(metal, la) >> 15) + (MUL16(n, lb) >> 14);
                    lo += MUL16(f, bd) >> 15;
                    int hp = clamp15(in - lo - (MUL16(q, bd) >> 15));
                    bd = clamp15(bd + (MUL16(f, hp) >> 15));
                    int y = clamp15(hp + (MUL16(bd, bp_mix) >> 15));
                    y = MUL16(y, ea) >> 15;
                    o[0] = clamp15(MUL16(y, gl) >> 14) << 16;
                    o[1] = clamp15(MUL16(y, gr) >> 14) << 16;
                    o += 2;
                    ea += da;
                }
                v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph[3] = p3; v->ph[4] = p4; v->ph[5] = p5;
                break;
            }
        }
        v->a.cur = ea; v->b.cur = eb; v->c.cur = ec;
        v->lo = clamp15(lo); v->bd = bd; v->last = last;
        v->seed = seed;
        v->t += (u32)SUB;
    }
    const u32 QUIET = 1u << 18;                                     // about -78 dB
    if (v->family == SNARE) alive = v->a.level > QUIET || v->b.level > QUIET;
    else if (v->family == CLAP) alive = v->a.level > QUIET || v->b.level > QUIET || v->bursts != 0;
    else alive = v->a.level > QUIET;
    if (v->t > 88200u * 8u) alive = 0;                               // never longer than 8 seconds
    if (!alive) v->sounding = 0;
    return alive;
}

// ---------------------------------------------------------------------------------------------------- the page

static volatile u32 shown_where, shown_how;
static u32 stood, refusal_said;

extern "C" void drums909_shown(unsigned where, unsigned how) OP1F_NAMED("drums909_shown");
extern "C" void drums909_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// What each key moves: the crowd (kicks), the wall (snares, rim, claps, toms) or the lasers (hats and cymbals).
enum { P_CROWD, P_WALL, P_LASERS, PIECES };
static const u8 PIECE[32] = {0, 0, 1, 1, 1, 1, 1, 2, 1, 2, 1, 2, 0, 2, 1, 1, 1, 1, 0, 2, 1, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0};
static const unsigned KEY_COLOUR[PIECES] = {clawd::GREY, clawd::MID, clawd::OCHRE};

// What the page has seen of the strikes: when each piece of the kit was last struck, and the last of all.
static struct {
    u32 slot, count, any, last, last_at, at[PIECES];
} seen = {99u, 0, 0, 0, 0, {0}};

static void follow(u32 slot, u32 ms) {
    const u32 count = strike_count[slot];
    if (seen.slot != slot) {                              // another drum sound's page: only strikes from now on move
        seen.slot = slot;
        seen.count = count;
        seen.any = 0;
        for (u32 i = 0; i < (u32)PIECES; ++i) seen.at[i] = 0;
    }
    if (count - seen.count > 8u) seen.count = count - 8u;
    while (seen.count != count) {
        const u32 piece = PIECE[strike_key[slot][seen.count & 7u] & 31u];
        seen.at[piece] = seen.last_at = ms;
        seen.last = piece;
        seen.any = 1;
        ++seen.count;
    }
}

// How lit a piece still is, 0 to 256: from its strike down over `life` ms.
static int lit(u32 piece, u32 ms, int life) {
    if (!seen.at[piece]) return 0;
    const u32 age = ms - seen.at[piece];
    return age < (u32)life ? 256 - (int)clawd::udiv(age << 8, (u32)life) : 0;
}

static void ellipse(void* canvas, int cx, int cy, int rx, int ry, int width, unsigned colour) {
    int px = cx + rx, py = cy;
    for (int i = 2; i <= 32; i += 2) {
        const int x = cx + ((rx * screen::cosine(i)) >> 14), y = cy + ((ry * screen::sine(i)) >> 14);
        op1f_paint_line(canvas, px, py, x, y, width, colour);
        px = x;
        py = y;
    }
}

static void paint(void* canvas, u32 ms, u32 where, u32 how, bool shift) {
    using clawd::GREY;
    using clawd::MID;
    using clawd::FAINT;
    using clawd::RED;
    using clawd::BLACK;
    using clawd::field;
    const u32 slot = (where - (u32)OP1F_PLACE_DRUM) & 7u;
    follow(slot, ms);
    const u32 key = g_page_key[slot] <= (u32)KEYS ? g_page_key[slot] : 0;
    const int life = 150 + ((key ? panel::value(PANEL, where, panel::DECAY + key - 1u) : 50) << 2);
    const int tone = key ? panel::value(PANEL, where, panel::TONE + key - 1u) : 50;
    const int snap = key ? panel::value(PANEL, where, panel::SNAP + GROUP[key - 1u]) : 50;
    const int kick = lit(P_CROWD, ms, life), wall = lit(P_WALL, ms, life), hat = lit(P_LASERS, ms, life);

    // The warehouse: a hatched wall that flashes with snares and claps, wider with snap.
    static const unsigned INKS[clawd::Field::COLOURS] = {FAINT, MID, MID, MID, MID, MID};
    field.clear();
    const int flash = wall > 140 ? 90 + ((snap * 394) >> 8) : 0;
    for (int r = 0; r < 10; ++r)
        for (int c = r & 1; c < 78; c += 2) {
            const int d = (c < 39 ? 39 - c : c - 39) + r * 2;
            if (d <= 16) continue;
            const bool on = clawd::scatter((u32)c, (u32)r) < flash;
            field.put(c, r, on ? '/' : '.', on ? 1 : 0);
        }
    field.paint(canvas, 6, 28, INKS);

    // Lasers: hats and cymbals fire them, tone fans them out.
    static const unsigned BEAM[3] = {RED, clawd::GREEN, clawd::LIGHT_BLUE};
    for (int i = 0; i < 6 && hat > 30; ++i) {
        const int side = i & 1 ? 1 : -1, from = 240 + side * 100;
        const int turn = (i >> 1) * 2503 - 522 + ((tone * 9345) >> 8) + ((clawd::sine(clawd::spin(ms, 8830) + i * 13107) * 1669) >> 14);
        op1f_paint_line(canvas, from, 26, from - side * (((clawd::sine(turn) * 260) >> 14) - 30), 26 + ((clawd::cosine(turn) * 112) >> 14),
                        hat > 154 ? 2 : 1, BEAM[i >> 1]);
    }
    op1f_paint_box(canvas, 131, 24, 18, 6, MID);
    op1f_paint_box(canvas, 331, 24, 18, 6, MID);

    // Clawd nods into the kick, leans over to the other deck in 0.3 s and swaps its arms; it straightens up when the
    // kicks stop.
    static struct { u32 kick; int side, from, turn; } sat = {0, 0, 0, 0};
    if (seen.at[P_CROWD] != sat.kick) { sat.kick = seen.at[P_CROWD]; sat.turn ^= 1; }
    const int side = sat.turn;
    const u32 kicked = seen.at[P_CROWD] ? ms - seen.at[P_CROWD] : 99999u;
    int over = 0;
    if (kicked < 900u) {
        const int to = side ? 256 : -256, t = kicked < 300u ? clawd::slowing(((int)kicked * 218) >> 8) : 256;
        if (sat.side != to) { sat.from = sat.side; sat.side = to; }
        over = sat.from + (((to - sat.from) * t) >> 8);
    } else if (kicked < 1200u) {
        over = (sat.side * (256 - clawd::slowing(((int)(kicked - 900u) * 218) >> 8))) >> 8;
    } else sat.side = sat.from = 0;
    clawd::Pose pose;
    pose.legs = clawd::NO_LEGS;
    pose.phones = 1;
    pose.eyes = clawd::SHADES;
    clawd::lean(pose, over, 6);
    clawd::idle(pose, seen.any ? ms - seen.last_at : 1500u + (ms & 0xffffffu), 6);
    pose.lift -= (kick * 6 + 128) >> 8;
    pose.left = side ? 0 : 2;
    pose.right = side ? 2 : 0;
    clawd::body(canvas, 204, 50, 6, pose);

    // Two decks and the box, its 24 keys along the front.
    op1f_paint_box(canvas, 118, 100, 244, 30, BLACK);
    op1f_paint_box(canvas, 120, 102, 240, 26, FAINT);
    op1f_paint_box(canvas, 120, 102, 240, 2, GREY);
    const int platter = clawd::spin(ms, 33554);
    for (int x = 156; x < 400; x += 168) {
        ellipse(canvas, x, 115, 24, 9, 2, GREY);
        ellipse(canvas, x, 115, 13, 5, 1, MID);
        op1f_paint_box(canvas, x - 2, 113, 4, 4, RED);
        op1f_paint_box(canvas, x + ((clawd::cosine(platter) * 18) >> 14), 115 + ((clawd::sine(platter) * 7) >> 14), 3, 2, clawd::WHITE);
    }
    op1f_paint_box(canvas, 196, 104, 88, 22, clawd::LIGHT);
    op1f_paint_box(canvas, 200, 107, 22, 7, BLACK);
    op1f_paint_text(canvas, 228, 107, "909", BLACK, 1);
    op1f_paint_box(canvas, 256, 107, 24, 7, clawd::OCHRE);
    for (int i = 0; i < (int)KEYS; ++i) op1f_paint_box(canvas, 204 + i * 3, 118, 2, 5, key == (u32)i + 1u ? RED : KEY_COLOUR[PIECE[i]]);

    // The crowd jumps with the kick.
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 19 + r; ++i) {
            const int x = (r ? 8 : 20) + i * 24, up = (kick * (1280 + clawd::scatter((u32)i, (u32)r) * 6)) >> 16;
            const int y = (r ? 144 : 133) - up;
            const unsigned c = r ? GREY : clawd::DIM;
            op1f_paint_box(canvas, x - 2, y - 1, 18, 24, BLACK);
            op1f_paint_box(canvas, x + 6, y + 1, 4, 8, c);
            op1f_paint_box(canvas, x + 4, y + 3, 8, 4, c);
            op1f_paint_box(canvas, x + 2, y + 9, 11, 149 - y, c);
            if (kick > 77 && clawd::scatter((u32)i, (u32)r + (seen.at[P_CROWD] >> 4)) < 154) {
                op1f_paint_line(canvas, x + 2, y + 10, x - 1, y, 2, c);
                op1f_paint_line(canvas, x + 12, y + 10, x + 15, y, 2, c);
            }
        }
    op1f_paint_box(canvas, 0, 158, 480, 6, BLACK);

    screen::Text tag;
    if (key) tag.put(KIT[key - 1u].name).put("  key ").put((int)key);
    else tag.put("strike a key");
    clawd::header(canvas, "clawd 909 drums", tag.s, false, (how & (u32)OP1F_SHOWN_OFF) != 0);
    panel::slots(canvas, PANEL, where, key, g_page_pitch[slot] >> 25, shift, "snap");      // the pitch in semitones
}

extern "C" int drums909_input(const Op1fInput* e) OP1F_NAMED("drums909_input");
extern "C" int drums909_input(const Op1fInput* e) { return panel::input(e, shown_how); }

extern "C" void drums909_frame(const Op1fFrame* now) OP1F_NAMED("drums909_frame");
extern "C" void drums909_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!stood) {                                         // the base's blank page, to paint on
        if (op1f_page_stand_in(&op1f_card_clawd_909_drums, ASK, 0)) stood = 1;
        else if (!refusal_said) {
            refusal_said = 1;
            op1f_log(2, "../src/main/drums909.cpp", 1, "909 drums: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_clawd_909_drums && (how & (u32)OP1F_SHOWN_UP) && where >= (u32)OP1F_PLACE_DRUM && where < (u32)OP1F_PLACE_DRUM + 8u) {
        const u32 key = g_page_key[where - (u32)OP1F_PLACE_DRUM];
        panel::turn(PANEL, where, key);
        if (now->canvas != 0) paint(now->canvas, now->ms | 1u, where, how, now->shift != 0);
    }
}
