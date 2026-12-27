// 808 bass: a melodic, boomy sine bass engine for the OP-1 Field, built on open-field's level 9 and 10 engine API.
// MIT License, see NOTICE. Written from scratch; no samples, no code or assets from any hardware maker.
//
// It plays like any synth engine: every key plays the bass, two octaves under that key's pitch. One voice, per block of 128 frames
// at 88,200 Hz:
//
//   sine two octaves under the key, so the lowest F at octave 0 is 44 Hz  (+ "sub": one octave lower still)
//     pitch starts higher and falls to the note at note start ("punch", over "punch time")
//   x the engine's own level, falling away over "decay" (independent of the OP-1's envelope)
//   -> "drive": gain into a smooth soft clipper (straight below half scale, so drive 0 stays clean)
//   x "level" (with a make-up gain that keeps heavy drive from getting much louder)
//   -> "tone": a two-pole low-pass, so heavy drive stays round (its corner follows notes above C2)
//   + "click": a short filtered noise tick at note start
//   -> a gentle high-pass near 7 Hz that removes any DC offset
//   -> a last soft clip, so the whole thing can run hot: it leans on full scale and never wraps
//
// Velocity adds a little punch depth and a little drive. The firmware applies the amp envelope (ADSR), velocity
// loudness, glide/portamento, pitch bend and the mono/legato play modes itself, so none of those are done here: the
// `step` the firmware hands in already carries glide and bend.
//
// Rules for `bass808_render` (open-field docs/level-9.md): audio thread, no calls, no floats, no division, no 64-bit
// multiply, small stack, every output frame written. Everything about a note lives in the voice memory the base
// hands in, so the engine can also sound on a pack's extra sounds (op1f_extra_engine_twice).

#include "build_r6e_card.h"
#include "bass808_tables.h"
#include "clawd.h"
#include "scene_tables.h"

typedef unsigned int u32;

#if defined(_MSC_VER)
#define B8_INLINE static __forceinline
#define B8_WEAK
#else
#define B8_INLINE static inline __attribute__((always_inline))
#define B8_WEAK __attribute__((weak))
#endif

extern "C" const Op1fCard op1f_card_clawd_808_bass OP1F_NAMED("op1f_card_clawd_808_bass");
// Base 59's call, weak: on an older base its address is 0 and the engine runs as before.
extern "C" int op1f_extra_engine_twice(const Op1fCard* card, const char* name) OP1F_NAMED("op1f_extra_engine_twice") B8_WEAK;

enum { VALUES = 8, FRAMES = 128, ASK = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52, VOICE_BYTES = 64 };
enum { PUNCH = 0, PUNCH_TIME = 1, DECAY = 2, DRIVE = 3, TONE = 4, CLICK = 5, SUB = 6, LEVEL = 7 };

static const u32 FULL = 1u << 30;            // the engine's own level and the punch, at the top (Q30)
static const u32 STEP_MOST = 1u << 28;       // highest note step used: about 5.5 kHz
static const u32 INC_MOST = 1u << 30;        // highest phase step after the punch: a quarter of the rate, 22 kHz
static const u32 STEP_A5 = 42852282u;        // 880 Hz: above this, drive eases off so high notes stay clean
static const u32 STEP_C2 = 3196104u;         // 65.4 Hz: above this, the tone's corner rises with the note
static const int TONE_MOST = 2786;           // the tone's widest coefficient (16 kHz), Q12
static const int OUT_MOST = (1 << 20) - 1;   // the chain after the clipper runs at 2^20 = full scale
static const int KNEE = 629146;              // 0.6 of full scale: where the last soft clip starts
static const int CLICK_FALL = 32397;         // the click's level per frame, Q15: falls by e in about 1 ms
static const int CLICK_COLOUR = 9830;        // the click noise's low-pass, Q15 (a corner near 5 kHz)
enum { LOWER = 2 };                          // octaves between the key and the note
enum { SEGMENT = 8, SEGMENTS = FRAMES / SEGMENT };   // pitch and level move every 8 frames (0.09 ms)

// One voice's memory, 64 bytes, zeroed by the base when given.
struct Voice {
    u32 phase, sub_phase;   // oscillators, 2^32 = one cycle
    u32 punch;              // pitch punch left, Q30 (FULL at note start, falls to 0)
    u32 level;              // the engine's own level, Q30
    int click;              // click level left, Q15
    u32 seed;               // click noise (xorshift)
    int lp1, lp2;           // tone low-pass, two poles, 2^20 = full scale
    int click_lp;           // click noise low-pass, Q13
    int dc;                 // DC-blocking high-pass: the slow average it takes away, 2^28 = full scale
    u32 sounding;           // a note began since the voice was handed over
    u32 spare[5];
};
static_assert(sizeof(Voice) == VOICE_BYTES, "a voice's memory is 64 bytes, as the recipe asks");

// For the page: whose the newest note is, how many began, that voice's level (Q15) and a count of its blocks.
static const Voice* volatile newest;
static volatile u32 begun, level_seen, blocks_seen;

// A 16 x 16 -> 32-bit multiply (one cycle on the Blackfin). Both sides must fit in 16 signed bits.
#define M16(a, b) ((int)(short)(a) * (int)(short)(b))
// (x * c) >> 16 for unsigned x below 2^32 and c below 2^16, without a 64-bit product.
B8_INLINE u32 mul16u(u32 x, u32 c) { return (x >> 16) * c + (((x & 0xffffu) * c) >> 16); }
// The sine of a phase, Q15: table read with a straight line between entries.
B8_INLINE int sine(u32 phase) {
    u32 i = phase >> 22;
    int a = SINE[i], b = SINE[i + 1u];
    return a + (M16(b - a, (phase >> 7) & 0x7fffu) >> 15);
}
B8_INLINE int knob(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

extern "C" void bass808_render(const Op1fVoiceBlock* now) OP1F_NAMED("bass808_render");
extern "C" void bass808_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || v == 0) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        return;
    }
    if (now->events & (u32)OP1F_VOICE_FRESH) {           // handed anew: forget everything
        v->phase = v->sub_phase = 0;
        v->punch = v->level = 0;
        v->click = v->lp1 = v->lp2 = v->click_lp = v->dc = 0;
        v->seed = 0x9e3779b9u + now->voice;
        v->sounding = 0;
    }
    const int* value = now->values;
    int velocity = now->velocity >> 16;                  // 0 to 32512
    if (velocity < 0) velocity = 0;
    u32 from = v->level;                                 // the engine's level at the start of this block
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        if (!v->sounding || v->level < (FULL >> 10)) {   // from (near) silence: start the waves at zero, at full level
            v->phase = v->sub_phase = 0;
            from = FULL;
        }                                                // else (a new note over a sounding one): no jump in the
        v->level = FULL;                                 // wave, the level climbs back to full over this block
        v->punch = FULL;
        v->click = (knob(value[CLICK]) * 320 * (16384 + (velocity >> 1))) >> 15;   // Q15, up to about 0.97
        v->sounding = 1;
        newest = v;
        begun = begun + 1u;
    }
    if (!v->sounding) {                                  // no note yet: silence
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        return;
    }

    // This block's settings.
    u32 step = now->step >> LOWER;                       // the keyboard starts where an 808 lives
    if (step > STEP_MOST) step = STEP_MOST;
    int drive = knob(value[DRIVE]);
    int depth = knob(value[PUNCH]) * 123;                // up to 3 x the note's frequency added, Q12
    depth = (depth * (3072 + (velocity >> 4))) >> 12;    // velocity: 0.75 to 1.25 of it
    u32 fall = PUNCH_FALL8[knob(value[PUNCH_TIME])];
    int gain = DRIVE_GAIN[drive];                        // Q8
    gain = (gain * (4096 + (((velocity >> 5) * drive) >> 7))) >> 12;   // velocity: up to about 1.2 x the drive
    for (u32 s = step; s > STEP_A5 && gain > 128; s >>= 1) gain = (gain * 3) >> 2;   // ease off above 880 Hz
    if (gain < 128) gain = 128;
    const short gain16 = (short)gain;
    const short after = (short)((DRIVE_AFTER[drive] * (knob(value[LEVEL]) * 327)) >> 15);  // Q15
    int tone = TONE_COEF[knob(value[TONE])];             // Q12
    for (u32 s = step; s > STEP_C2 && tone < TONE_MOST; s >>= 1) tone <<= 1;   // an octave up, the corner too
    if (tone > TONE_MOST) tone = TONE_MOST;
    const short sub = (short)(knob(value[SUB]) * 164);   // Q15, up to half
    const short main = (short)(32767 - sub);

    u32 to = mul16u(v->level, DECAY_FALL[knob(value[DECAY])]);
    v->level = to;
    if (newest == v) { level_seen = to >> 15; blocks_seen = blocks_seen + 1u; }
    int amp = (int)(from >> 11);                         // level, Q19, moving in a line from `from` to `to`
    int amp_step = ((int)(to >> 11) - amp) >> 4;        // per segment of 8 frames

    u32 phase = v->phase, sub_phase = v->sub_phase, punch = v->punch, seed = v->seed;
    int click = v->click, lp1 = v->lp1, lp2 = v->lp2, click_lp = v->click_lp, dc = v->dc;
    for (u32 g = 0; g < (u32)SEGMENTS; ++g) {
        // Pitch for these 8 frames: the note, plus the punch's share falling away.
        int lift = (depth * (int)(punch >> 14)) >> 16;   // Q12
        u32 inc = step + (step >> 12) * (u32)lift;
        if (inc > INC_MOST) inc = INC_MOST;
        u32 half = inc >> 1;
        punch = mul16u(punch, fall);
        amp += amp_step;
        int level32 = amp >> 4;                          // Q15
        const short level = (short)(level32 > 32767 ? 32767 : level32);
        for (u32 j = 0; j < (u32)SEGMENT; ++j) {
            phase += inc;
            sub_phase += half;
            int x = (M16(sine(phase), main) + M16(sine(sub_phase), sub)) >> 15;   // Q15
            x = M16(x, level) >> 15;                     // the engine's own decay
            // Drive: gain, then a soft clip that is straight to half scale and bends smoothly to full at 1.5.
            int u = M16(x, gain16) >> 8;
            int a = u < 0 ? -u : u;
            if (a > 16384) {
                if (a >= 49152) a = 32767;
                else { int d = a - 16384; a -= M16(d, d) >> 16; if (a > 32767) a = 32767; }
            }
            int y = M16(u < 0 ? -a : a, after) >> 10;    // 2^20 = full scale from here on
            // Tone: two one-pole low-passes.
            lp1 += ((y - lp1) >> 4) * tone >> 8;
            lp2 += ((lp1 - lp2) >> 4) * tone >> 8;
            int z = lp2;
            // Click: a short burst of soft noise.
            if (click) {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                click_lp += M16(((int)seed >> 19) - click_lp, CLICK_COLOUR) >> 15;
                z += M16(click_lp, click) >> 8;
                click = M16(click, CLICK_FALL) >> 15;
            }
            // DC blocker: take away a slow average of the signal (a gentle high-pass near 7 Hz).
            dc += ((z << 8) - dc) >> 11;
            int o = z - (dc >> 8);
            // The last soft clip: straight to 0.6 of full scale, then bending to 0.95 at 1.3.
            int m = o < 0 ? -o : o;
            if (m > KNEE) {
                int d = (m - KNEE) >> 5;                 // 0 to 22938 at the bend's end
                if (d > 22937) d = 22937;
                m = KNEE + ((d - (M16(d, d) >> 16) - (M16(d, d) >> 18) - (M16(d, d) >> 19)) << 5);
                o = o < 0 ? -m : m;
            }
            *out++ = (int)((u32)o << 11);
        }
    }
    v->phase = phase; v->sub_phase = sub_phase; v->punch = punch; v->click = click; v->seed = seed;
    v->lp1 = lp1; v->lp2 = lp2; v->click_lp = click_lp; v->dc = dc;
}

// ---------------------------------------------------------------- the page (T1)

static const char* const NAMES[VALUES] = {"punch", "punch time", "decay", "drive", "tone", "click", "sub", "level"};

static volatile u32 shown_where, shown_how;
static struct { u32 stood, refusal_said, twice, begun, begun_at, blocks, heard_at; } page;

extern "C" void bass808_shown(unsigned where, unsigned how) OP1F_NAMED("bass808_shown");
extern "C" void bass808_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// The floor round the speaker shakes in rings that run outwards with the sound's own level; drive makes them heavier,
// sub adds slow ones.
static void paint_floor(void* canvas, u32 ms, const int* value, int level) {
    using clawd::field;
    using clawd::spin;
    static const unsigned INKS[clawd::Field::COLOURS] = {clawd::FAINT, clawd::MID, clawd::GREY, clawd::LIGHT, clawd::RED, clawd::RED};
    static const char RINGS[7] = ".-o*8#";
    enum { NEAREST = 46, FURTHEST = 238 };
    static unsigned char ring[FURTHEST + 1];                    // by distance: 0 bare, else a ring's place + 1
    static unsigned char ink[FURTHEST + 1];
    const int fast = spin(ms, 39946), slow = spin(ms, 19973), sub = value[SUB] * 98;                  // 0.6 at most, Q14
    const int size = (level * (8192 + value[LEVEL] * 115)) >> 15;                                    // Q14
    const int drive = 256 + ((value[DRIVE] * 1180) >> 8), steps = 640 + ((value[DRIVE] * 2228) >> 8);   // Q8
    for (int d = NEAREST; d <= (int)FURTHEST; ++d) {
        const int near = (clawd::sine(d * 1928 - fast) * (16384 - d * 55)) >> 14;
        const int w = near + ((clawd::sine(d * 819 - slow) * sub) >> 14);
        int fold = (((w * (size >> 2)) >> 12) * drive) >> 8;                                          // Q14
        if (fold > 16384) fold = 16384;
        ring[d] = 0;
        if (fold < 2950) continue;
        ring[d] = (unsigned char)(1 + clawd::clamp((fold * steps) >> 22, 0, 5));
        ink[d] = (unsigned char)(fold > 15700 && value[DRIVE] > 30 ? 4 : fold > 9000 ? (value[TONE] > 40 ? 3 : 2) : 1);
    }
    field.clear();
    for (int r = 0; r < 11; ++r) {
        int ninth = r * 3;
        while (ninth >= 9) ninth -= 9;
        for (int c = 0; c < 78; ++c) {
            const bool speck = ninth == 0;
            if (++ninth == 9) ninth = 0;
            const int d = FLOOR_FAR[r][c > 38 ? c - 39 : 38 - c];
            if (d < NEAREST || d > FURTHEST) continue;
            if (ring[d]) field.put(c, r, RINGS[ring[d] - 1], ink[d]);
            else if (speck) field.put(c, r, '.', 0);
        }
    }
    field.paint(canvas, 6, 70, INKS);
}

static void ellipse(void* canvas, int cx, int cy, int rx, int ry, unsigned colour) {
    int px = cx + rx, py = cy;
    for (int i = 1; i <= 32; ++i) {
        const int x = cx + ((rx * screen::cosine(i)) >> 14), y = cy + ((ry * screen::sine(i)) >> 14);
        op1f_paint_line(canvas, px, py, x, y, 2, colour);
        px = x;
        py = y;
    }
}

// Clawd on the speaker: each note's punch throws it up, as high as punch and for as long as punch time.
static void paint(void* canvas, u32 ms, u32 shift, u32 where, u32 how) {
    int value[VALUES];
    bool known[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        value[i] = 0;
        known[i] = op1f_param_heard(&op1f_card_clawd_808_bass, ASK, where, i, &value[i]) == 0;
        value[i] = known[i] ? knob(value[i]) : 0;
    }
    if (begun != page.begun) { page.begun = begun; page.begun_at = ms; }
    if (blocks_seen != page.blocks) { page.blocks = blocks_seen; page.heard_at = ms; }
    const int level = page.heard_at && ms - page.heard_at < 120u ? (int)level_seen : 0;
    const u32 age = page.begun_at ? ms - page.begun_at : 99999u;
    const u32 flight = 260u + ((u32)value[PUNCH_TIME] * 1075u >> 8);
    paint_floor(canvas, ms, value, level);

    const int cone = (((clawd::sine(clawd::spin(ms, 186414)) * level) >> 15) * 2 + 8192) >> 14;
    static const unsigned RING[5] = {clawd::GREY, clawd::DIM, clawd::MID, clawd::DIM, clawd::OCHRE};
    static const unsigned char WIDE[5] = {54, 45, 36, 27, 18}, HIGH[5] = {15, 12, 10, 7, 5};
    for (int q = 0; q < 5; ++q) ellipse(canvas, 240, 134 + (q > 2 ? cone : 0), WIDE[q], HIGH[q], RING[q]);
    for (int i = 0; i < 8; ++i) {
        const int turn = i * 8192 + 3932;
        op1f_paint_box(canvas, 239 + ((clawd::cosine(turn) * 62) >> 14), 133 + ((clawd::sine(turn) * 18) >> 14), 3, 3, clawd::GREY);
        if (age < 90u && value[CLICK] > 5) {                    // the click: sparks off the rim
            const int out = 62 + ((int)age * 77 >> 8);
            op1f_paint_text(canvas, 238 + ((clawd::cosine(i * 8192) * out) >> 14), 124 + ((clawd::sine(i * 8192) * out) >> 15), "+",
                            value[CLICK] > 50 ? clawd::WHITE : clawd::GREY, 1);
        }
    }
    clawd::Pose pose;
    pose.phones = 1;
    const u32 rise = (flight * 102u) >> 8;                       // up fast, down faster
    const int up = clawd::jump(pose, age, 4 + ((value[PUNCH] * 77) >> 8), 6, rise, flight - rise);
    clawd::idle(pose, level > 1000 ? 0u : age, 6);
    pose.eyes = up > 8 ? clawd::HAPPY : clawd::blink(ms) ? clawd::SHUT : clawd::OPEN;
    clawd::body(canvas, 204, 72 - up + (up ? 0 : cone), 6, pose);

    clawd::header(canvas, "clawd 808 bass", "sine bass", shift != 0, (how & (u32)OP1F_SHOWN_OFF) != 0);
    const u32 first = shift ? 4u : 0u;
    for (u32 k = 0; k < 4u; ++k) {
        screen::Text t;
        if (known[first + k]) t.put(value[first + k]);          // as heard
        else t.put("-");
        clawd::slot(canvas, k, NAMES[first + k], (value[first + k] * 2622) >> 8, t.s);
    }
}

extern "C" void bass808_frame(const Op1fFrame* now) OP1F_NAMED("bass808_frame");
extern "C" void bass808_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.stood) {                                    // the base's blank page, to paint on
        if (op1f_page_stand_in(&op1f_card_clawd_808_bass, ASK, 0)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "bass808.cpp", 1, "808 bass: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    // A note's whole state lives in the voice memory `render` is handed, so the engine may sound on several sounds
    // at once (the unit's own and a pack's extra sounds).
    if (!page.twice && &op1f_extra_engine_twice != 0) page.twice = op1f_extra_engine_twice(&op1f_card_clawd_808_bass, "clawd 808 bass") ? 1u : 0u;
    u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_clawd_808_bass && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, now->shift, where, how);
}
