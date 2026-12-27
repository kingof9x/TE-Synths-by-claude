// Macro Osc for the OP-1 Field: a synth engine for open-field (level 9, OS 1.7.3), in the unit's engine list (shift
// and T1 on a synth sound).
//
// The sound is Open-XY's Macro Osc (etcetc000/open-xy-core-machines, machines/macroosc at v1.10.0, MIT): Mutable
// Instruments Braids' 47 synthesis models (MIT, Emilie Gillet), with linear FM, bit and rate reduction and drift.
// Its source lies in machine/ as it was made for the OP-XY, with one change (machine/core.h: the delay-line pool can
// be sized, and here each voice keeps a pool of one slot in its own working memory). It runs at the OP-XY's rate,
// 64 frames at 44.1 kHz a block, and common/port.h brings each block up to the OP-1's 128 frames at 88.2 kHz.
//
// Values: knobs model, timbre, color, fm depth; with shift fm ratio, bits, rate, drift.
//
// The page: Clawd patched to two wheels of paisleys with the wave running round inside them, over a sheet of typed characters.
#define MACROOSC_DELAY_SLOTS 1
#include "build_r6e_card.h"
#include "port.h"
#include "clawd.h"
#include "scene.h"
#include "paisley.h"
#include "machine/engine.cpp"

typedef unsigned u32;
using opxy::i32;

extern "C" const Op1fCard op1f_card_clawd_braids OP1F_NAMED("op1f_card_clawd_braids");
extern "C" int op1f_extra_engine_twice(const Op1fCard* card, const char* name) OP1F_NAMED("op1f_extra_engine_twice") __attribute__((weak));

enum { VALUES = 8, FRAMES = 128, HALF = 64, ASK = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52, MODELS = 47 };
// The OP-1's order (blue, ochre, grey, red; then with shift) and the place of each in Macro Osc's own eight.
enum { MODEL, TIMBRE, COLOR, FM_DEPTH, FM_RATIO, BITS, RATE, DRIFT };
static const unsigned char MACHINE_PLACE[VALUES] = {0, 1, 2, 4, 3, 5, 6, 7};

struct VoiceMemory {
    macroosc::Voice voice;
    macroosc::Shared shared;      // this voice's one delay-line slot
    port::Up2 up;
    u32 begun;
    i32 half[HALF];
};

static volatile u32 newest_owner, heard, begins;   // blocks of the newest note, and notes begun, for the page
static i32 scope[HALF];            // the newest note's last block, for the page

static void to_q31(const int* value, i32* q) {
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        const int v = value[i];
        i32 x;
        if (i == MODEL) {
            const int m = v < 0 ? 0 : v >= MODELS ? MODELS - 1 : v;
            x = (i32)(m * 697 + 348) << 16;           // the middle of model m's share of the knob: Macro Osc picks m
        } else {
            x = port::q31_of(v);
        }
        q[MACHINE_PLACE[i]] = x;
    }
}

extern "C" void macroosc_render(const Op1fVoiceBlock* now) OP1F_NAMED("macroosc_render");
extern "C" void macroosc_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    VoiceMemory* m = (VoiceMemory*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || m == 0) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        return;
    }
    const u32 owner = now->slot * 8u + now->voice + 1u;
    if (now->events & (u32)OP1F_VOICE_FRESH) {
        for (u32 i = 0; i < 7; ++i) m->up.history[i] = 0;
        macroosc::initialize(m->voice, m->shared, owner);
        m->begun = 0;
    }
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        macroosc::start(m->voice, m->shared, owner);
        m->begun = 1;
        newest_owner = owner;
        begins = begins + 1u;
    }
    if (!m->begun) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        return;
    }
    i32 q[VALUES];
    to_q31(now->values, q);
    u32 step = now->step;
    if (step > 0x7fffffffu) step = 0x7fffffffu;
    opxy::u32 pitch[HALF];
    for (u32 i = 0; i < (u32)HALF; ++i) pitch[i] = step << 1;   // the same frequency at half the rate
    macroosc::render(m->voice, m->shared, owner, m->half, q, pitch);
    if (owner == newest_owner) {
        for (u32 i = 0; i < (u32)HALF; ++i) scope[i] = m->half[i];
        heard = heard + 1u;
    }
    i32 doubled[FRAMES];
    port::up2(m->up, m->half, doubled);
    for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = (int)doubled[k];
}

extern "C" void macroosc_reset(unsigned slot, unsigned voice, void* state) OP1F_NAMED("macroosc_reset");
extern "C" void macroosc_reset(unsigned slot, unsigned voice, void* state) {
    (void)slot;
    (void)voice;
    if (state == 0) return;
    u32* words = (u32*)state;
    for (u32 i = 0; i < (u32)(sizeof(VoiceMemory) / 4u); ++i) words[i] = 0;
}

// ---------------------------------------------------------------- the page

static volatile u32 shown_where, shown_how;
static struct { u32 stood, refusal_said, twice, heard, heard_at, begins, begun_at; int loud; } page;

extern "C" void macroosc_shown(unsigned where, unsigned how) OP1F_NAMED("macroosc_shown");
extern "C" void macroosc_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static const char MODEL_NAMES[MODELS][5] = {"csaw", "mrph", "swsq", "fold", "buzz", "sqsb", "swsb", "sqsy", "swsy", "saw3", "sqr3",
                                            "tri3", "sin3", "ring", "swrm", "comb", "toy*", "zlpf", "zpkf", "zbpf", "zhpf", "vosm",
                                            "vowl", "vfof", "harm", "fm", "fbfm", "wtfm", "pluk", "bowd", "blow", "flut", "bell",
                                            "drum", "kick", "cymb", "snar", "wtbl", "wmap", "wlin", "wtx4", "nois", "twnq", "clkn",
                                            "clou", "prtc", "qpsk"};
static const char* const NAMES[VALUES] = {"model", "timbre", "color", "fm depth", "fm ratio", "bits", "rate", "drift"};
static const unsigned char RATIO_HALVES[12] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16};

static int model_of(int v) { return v < 0 ? 0 : v >= MODELS ? MODELS - 1 : v; }

static void value_text(u32 i, int v, screen::Text& t, int& fraction) {
    if (v < 0) v = 0;
    fraction = v >> 5;
    switch (i) {
        case MODEL: {
            const int m = model_of(v);
            t.put(MODEL_NAMES[m]);
            fraction = (m * 22) + 11;                        // 1024 / 47 a model
            break;
        }
        case FM_RATIO: {                                     // as Macro Osc reads it: 0.5 to 8, between its anchors
            const u32 position = (u32)v * 11u, index = position >> 15;
            const u32 halves = index >= 11u ? 16u : RATIO_HALVES[index];
            t.put("x").fixed((int)halves * 5, 1);           // halves / 2, in tenths
            break;
        }
        case BITS: t.put((int)macroosc::BitsFromParameter(port::q31_of(v))).put(" bit"); break;
        case RATE: t.fixed((int)((macroosc::RateStepQ16(port::q31_of(v)) * 441u) >> 16), 1).put(" khz"); break;
        default: t.put((v * 100 + 16384) >> 15).put("%"); break;
    }
}

// The page is after the art printed on the panel of the module the sound comes from, drawn anew (paisley.h): two wheels,
// each a pair of large paisleys curled round each other in a scalloped edge, patched to Clawd with dotted cables, over a
// sheet of typed characters and a woven strip. In the unit's own colours: ochre for timbre, blue for color, red for both.

// The model's own wave at `turn`, about Q14: the model gives its overtone, timbre how strong that is.
static int wave_at(int turn, int model, int timbre) {
    return (clawd::sine(turn) * 11 + ((clawd::sine(turn * (2 + (model & 3))) * (timbre >> 7)) >> 5)) >> 4;
}

// One wheel, drawn once a picture and shown twice: as it is at the left, as its mirror image in other colours at the
// right. It looks the same turned by half a turn, so every dot is set twice.
struct Wheel {
    enum { W = 120, H = 120, MIDDLE = 60, AT_X = 62, AT_Y = 92, COLOURS = 8 };       // AT_: where it stands on the screen
    enum { NOTHING, INK_DIM, INK_MID, INK_GREY, INK_LIGHT, INK_WHITE, INK_ONE, INK_TWO };   // ONE, TWO: a paisley's own colour
    unsigned char at[H][W];
    short left[H], right[H];                                 // what each row covers: no characters show through it
    int c, s;                                                // how far it is turned

    void clear(int turn) {
        u32* words = (u32*)(void*)&at[0][0];
        for (u32 i = 0; i < (u32)(W * H) / 4u; ++i) words[i] = 0;
        for (int y = 0; y < H; ++y) { left[y] = W; right[y] = -1; }
        c = clawd::cosine(turn);
        s = clawd::sine(turn);
    }
    int x_of(int x, int y) const { return (MIDDLE << 4) + ((x * c - y * s) >> 14); }
    int y_of(int x, int y) const { return (MIDDLE << 4) + ((x * s + y * c) >> 14); }
    void dot(int x, int y, int size, int ink) {
        const int other = ink == INK_ONE ? INK_TWO : ink;
        for (int r = y; r < y + size; ++r) {
            if ((unsigned)r >= (unsigned)H) continue;
            for (int q = x; q < x + size; ++q)
                if ((unsigned)q < (unsigned)W) {
                    at[r][q] = (unsigned char)ink;
                    at[H - 1 - r][W - 1 - q] = (unsigned char)other;
                }
            const int from = x < 0 ? 0 : x, to = x + size > W ? W : x + size;
            if (from < left[r]) left[r] = (short)from;
            if (to > right[r]) right[r] = (short)to;
            if (W - to < left[H - 1 - r]) left[H - 1 - r] = (short)(W - to);
            if (W - from > right[H - 1 - r]) right[H - 1 - r] = (short)(W - from);
        }
    }
    void line(int x0, int y0, int x1, int y1, int size, int ink) {      // Q4 pixels
        x0 >>= 4; y0 >>= 4; x1 >>= 4; y1 >>= 4;
        const int wide = x1 < x0 ? x0 - x1 : x1 - x0, tall = y1 < y0 ? y0 - y1 : y1 - y0;
        const int right_way = x1 < x0 ? -1 : 1, down_way = y1 < y0 ? -1 : 1;
        int off = wide - tall;
        for (int n = wide > tall ? wide : tall; n >= 0; --n) {
            dot(x0, y0, size, ink);
            const int twice = 2 * off;
            if (twice > -tall) { off -= tall; x0 += right_way; }
            if (twice < wide) { off += wide; y0 += down_way; }
        }
    }
    void between(const short* a, const short* b, int size, int ink) {   // two points of the table
        line(x_of(a[0], a[1]), y_of(a[0], a[1]), x_of(b[0], b[1]), y_of(b[0], b[1]), size, ink);
    }
    void layer(int which, int size, int ink) {
        for (int i = 1; i < PAISLEY_POINTS; ++i) between(PAISLEY_AT[which][i - 1], PAISLEY_AT[which][i], size, ink);
    }
    // Whether a character at (x, y) of the screen would show through it.
    bool covers(int x, int y) const {
        const int r = y - AT_Y + 3 + MIDDLE, q = (x < 240 ? x : 474 - x) - AT_X + MIDDLE;
        return (unsigned)r < (unsigned)H && q + 6 > left[r] && q < right[r];
    }
    void paint(void* canvas) const {
        static const unsigned short INK[2][COLOURS] = {
            {0, (unsigned short)clawd::DIM, (unsigned short)clawd::MID, (unsigned short)clawd::GREY, (unsigned short)clawd::LIGHT,
             (unsigned short)clawd::WHITE, (unsigned short)clawd::LIGHT_OCHRE, (unsigned short)clawd::RED},
            {0, (unsigned short)clawd::DIM, (unsigned short)clawd::MID, (unsigned short)clawd::GREY, (unsigned short)clawd::LIGHT,
             (unsigned short)clawd::WHITE, (unsigned short)clawd::LIGHT_BLUE, (unsigned short)clawd::RED}};
        for (int y = 0; y < H; y += 3) {
            clawd::clear_dots();
            bool any = false;
            for (int r = 0; r < 3 && y + r < H; ++r) {
                unsigned short* row = clawd::dots.at + r * 480;
                for (int x = left[y + r]; x < right[y + r]; ++x) {
                    const u32 k = at[y + r][x];
                    if (!k) continue;
                    row[AT_X - MIDDLE + x] = INK[0][k];
                    row[479 - AT_X + MIDDLE - x] = INK[1][k];
                    any = true;
                }
            }
            if (any) op1f_paint_block(canvas, 0, AT_Y - MIDDLE + y, 480, 3, clawd::dots.at, 480, 0);
        }
    }
};
CLAWD_WORDS static Wheel wheel;

// The wave runs round inside each paisley. The model gives it its turns and its overtone, timbre how high that stands,
// color a second wave in the paisley's own colour, fm depth shakes it at the fm ratio, bits step its height, rate how
// long it holds one, and the sound's own level makes it swell. The wheels turn against each other; drift makes them waver.
static void draw_wheel(const int* value, int model, u32 ms, int loud, u32 since) {
    using namespace clawd;
    Wheel& o = wheel;
    o.clear(spin(ms, 703) + (((sine(spin(ms, 9000)) * (value[DRIFT] >> 4)) >> 14)));
    const int struck = since < 340u ? (int)((since * (u32)(PAISLEY_SCALLOPS / 2)) >> 8) : 99;      // the hit runs round the lace
    for (int i = 0; i < PAISLEY_LACE / 2; ++i) {
        const int scallop = (int)(((u32)i * (65536u / PAISLEY_ARC + 1u)) >> 16);
        const bool hit = scallop == struck || scallop + 1 == struck;
        o.between(PAISLEY_SCALLOP[i], PAISLEY_SCALLOP[i + 1], 1, hit ? Wheel::INK_WHITE : Wheel::INK_MID);
        if (i - scallop * PAISLEY_ARC == PAISLEY_ARC / 2) {                 // a seed in the middle of each, a light going round
            const short* p = PAISLEY_SCALLOP[i];
            const int x = o.x_of((p[0] * 15) >> 4, (p[1] * 15) >> 4) >> 4, y = o.y_of((p[0] * 15) >> 4, (p[1] * 15) >> 4) >> 4;
            o.dot(x - 1, y - 1, 2, ((scallop + (int)(ms >> 8)) & 3) == 0 ? Wheel::INK_ONE : Wheel::INK_GREY);
        }
    }
    int px = 0, py = 0;
    for (int i = 0; i <= 32; ++i) {                                          // the rim: half of it, and half again by itself
        const int x = (Wheel::MIDDLE << 4) + ((cosine(i * 1024) * PAISLEY_RADIUS) >> 10), y = (Wheel::MIDDLE << 4) + ((sine(i * 1024) * PAISLEY_RADIUS) >> 10);
        if (i) o.line(px, py, x, y, 1, Wheel::INK_LIGHT);
        px = x;
        py = y;
    }

    o.layer(PAISLEY_LADDER_OUT, 1, Wheel::INK_DIM);
    o.layer(PAISLEY_LADDER_IN, 1, Wheel::INK_MID);
    const int bright = 3 + ((loud * 4) >> 15), run = (int)(ms >> 6);
    int rung = run - (int)udiv((u32)run, 12u) * 12;
    for (int i = 0; i < PAISLEY_POINTS; ++i) {                               // the ladder's rungs, a light climbing them
        int k = i - rung;
        while (k < 0) k += 12;
        while (k >= 12) k -= 12;
        o.between(PAISLEY_AT[PAISLEY_LADDER_OUT][i], PAISLEY_AT[PAISLEY_LADDER_IN][i], 1, k < bright ? Wheel::INK_LIGHT : Wheel::INK_DIM);
    }
    o.layer(PAISLEY_EDGE, 1, Wheel::INK_LIGHT);
    for (int i = 1; i < PAISLEY_POINTS; i += 2) {
        const short* p = PAISLEY_AT[PAISLEY_BEADS][i];
        o.dot(o.x_of(p[0], p[1]) >> 4, o.y_of(p[0], p[1]) >> 4, 2, (((i >> 1) - (int)(ms >> 7)) & 7) < 2 ? Wheel::INK_ONE : Wheel::INK_GREY);
    }

    const int turns = (int)udiv((u32)(3 + (int)udiv((u32)model * 4u, 47u)) << 16, PAISLEY_POINTS - 1);
    const int half_turn = (int)udiv(32768u, PAISLEY_POINTS - 1);
    const int high = (24 + ((value[TIMBRE] * 74) >> 15)) * (100 + ((loud * 156) >> 15)) >> 8;     // Q4 pixels
    const int hold = 1 + (((32767 - value[RATE]) * 6 + 16384) >> 15), ratio = 256 + ((value[FM_RATIO] * 2048) >> 15);
    const u32 step = 1u + (u32)(((32767 - value[BITS]) * 55) >> 15), over = udiv(65536u, step) + 1u;      // Q4 pixels
    for (int pass = value[COLOR] > 3000 ? 0 : 1; pass < 2; ++pass) {
        int height = 0, count = 0;
        for (int i = 0; i < PAISLEY_POINTS; ++i) {
            if (count == 0) {
                const int turn = i * turns + (int)spin(ms, 25000) + (pass ? 0 : 20000)
                               + ((sine(((i * half_turn * ratio) >> 7) - (int)spin(ms, 60000)) * (value[FM_DEPTH] >> 2)) >> 13);
                int w = (wave_at(turn, model, value[TIMBRE]) * high) >> 14;
                if (!pass) w = (w * value[COLOR]) >> 15;
                w = (w * sine((i * half_turn) & 32767)) >> 14;                       // nothing at the tail's two ends
                height = (int)(((u32)(w + 2048) * over) >> 16) * (int)step - 2048;
            }
            if (++count >= hold) count = 0;
            const short *p = PAISLEY_AT[pass ? PAISLEY_WAVE : PAISLEY_SECOND][i], *n = PAISLEY_OUT[pass ? 0 : 1][i];
            const int x = p[0] + ((n[0] * height) >> 8), y = p[1] + ((n[1] * height) >> 8);
            const int qx = o.x_of(x, y), qy = o.y_of(x, y);
            if (i) o.line(px, py, qx, qy, pass ? 2 : 1, pass ? Wheel::INK_WHITE : Wheel::INK_ONE);
            px = qx;
            py = qy;
        }
    }
    int lit = (int)(ms >> 8);
    lit -= (int)udiv((u32)lit, 6u) * 6;
    for (int i = 0; i < PAISLEY_LEAVES; ++i) {                              // leaves down the body
        const int ink = i == lit ? Wheel::INK_WHITE : (i & 1) && value[COLOR] > 3000 ? Wheel::INK_ONE : Wheel::INK_MID;
        o.between(PAISLEY_LEAF[i][0], PAISLEY_LEAF[i][1], 1, ink);
        o.between(PAISLEY_LEAF[i][1], PAISLEY_LEAF[i][2], 1, ink);
    }
    // the flower in the head turns the other way, and opens with the sound
    const int hx = o.x_of(PAISLEY_HEART[0], PAISLEY_HEART[1]), hy = o.y_of(PAISLEY_HEART[0], PAISLEY_HEART[1]);
    const int size = 104 + ((loud * 28) >> 15), back = -3 * spin(ms, 703);
    for (int k = 0; k < 6; ++k) {
        const int a = back + k * 10923;
        const int tx = hx + ((cosine(a) * size) >> 14), ty = hy + ((sine(a) * size) >> 14), mid = (size * 11) >> 4;
        const int lx = hx + ((cosine(a - 3600) * mid) >> 14), ly = hy + ((sine(a - 3600) * mid) >> 14);
        const int rx = hx + ((cosine(a + 3600) * mid) >> 14), ry = hy + ((sine(a + 3600) * mid) >> 14);
        o.line(hx, hy, lx, ly, 1, Wheel::INK_LIGHT);
        o.line(lx, ly, tx, ty, 1, Wheel::INK_LIGHT);
        o.line(tx, ty, rx, ry, 1, Wheel::INK_LIGHT);
        o.line(rx, ry, hx, hy, 1, Wheel::INK_LIGHT);
    }
    o.dot((hx >> 4) - 1, (hy >> 4) - 1, 3, Wheel::INK_ONE);
    const int kx = o.x_of(PAISLEY_HOOK[0], PAISLEY_HOOK[1]) >> 4, ky = o.y_of(PAISLEY_HOOK[0], PAISLEY_HOOK[1]) >> 4;
    static const signed char RING[8][2] = {{3, 0}, {2, 2}, {0, 3}, {-2, 2}, {-3, 0}, {-2, -2}, {0, -3}, {2, -2}};
    for (int k = 0; k < 8; ++k) o.dot(kx + RING[k][0], ky + RING[k][1], 1, Wheel::INK_ONE);
}

enum { STRIP = 146, FLOOR = 143 };                              // the woven strip's row, and where Clawd stands

// The sheet behind: characters, denser and lighter where slow swells and each note's ring pass over them, and the woven
// strip along the bottom.
static void typed_sheet(void* canvas, u32 ms, u32 since) {
    using namespace clawd;
    static const char RAMP[12] = " .:-=+*o%#@";
    field.clear();
    const int ring = since < 640u ? (int)(since * 180u) >> 8 : -999;
    const int a = spin(ms, 11650), b = spin(ms, 8060);
    for (int r = 1; r < 14; ++r) {
        const int dy = r * 8 - 60, tide = sine(r * 4900 - b);
        for (int c = 0; c < Field::COLUMNS; ++c) {
            const int dx = c * 6 - 237;
            int v = 26 + ((((sine(c * 2160 + a) * tide) >> 14) * 24) >> 14);
            const int from = scene::far(dx, (dy * 3) >> 1) - ring;
            if (from > -20 && from < 20) v += ((20 - scene::size(from)) * (640 - (int)since)) >> 7;
            const int k = v >> 4;
            if (k <= 0 || wheel.covers(c * 6, STRIP - 120 + r * 8)) continue;
            field.put(c, r, RAMP[k > 10 ? 10 : k], v > 120 ? 3 : v > 70 ? 2 : v > 44 ? 1 : 0);
        }
    }
    const int along = (int)(ms >> 8);
    for (int c = 0; c < Field::COLUMNS; ++c) {                    // twelve and a knot: the strip runs in from both sides
        if (wheel.covers(c * 6, STRIP)) continue;
        const int q = c < 40 ? c : 79 - c;
        const bool lit = since < 320u && scene::size(39 - q - ((int)since >> 3)) < 3;
        const int k = (int)((u32)(q * 5042) >> 16) * 13;
        const bool knot = q - k == 12;
        field.put(c, 15, knot ? 'o' : c < 40 ? '>' : '<', lit ? 5 : knot ? 4 : ((q - along) & 3) == 0 ? 2 : 1);
    }
    static const unsigned INKS[Field::COLOURS] = {DIM, DIM, MID, GREY, LIGHT, LIGHT_OCHRE};
    field.paint(canvas, 0, STRIP - 120, INKS);
    op1f_paint_box(canvas, 0, STRIP - 2, 480, 1, DIM);
    op1f_paint_box(canvas, 0, STRIP + 8, 480, 1, DIM);
}

// The dotted cables between the wheels and Clawd's hands: they swing as the wave does, and a note runs out along them.
static void cables(void* canvas, const int* value, int model, u32 ms, int loud, u32 since) {
    using namespace clawd;
    const int high = (4 + ((value[TIMBRE] * 19) >> 15)) * (90 + ((loud * 166) >> 15)) >> 8, now = (int)spin(ms, 24000);
    for (int j = 0; j < 4; ++j) {
        const int from = Wheel::AT_Y + j * 20 - 30, to = FLOOR - 19 + j * 3, size = j == 1 ? 3 : 2;
        int was = 0;
        for (int i = 0; i <= 20; ++i) {
            const int q = (i * 819) >> 6, bow = sine((q << 7) & 32767);           // 0 to 256 along it
            const int soft = i == 20 ? 256 : (q * q * (768 - 2 * q)) >> 16;
            int y = from + (((to - from) * soft) >> 8);
            if (i < 20) y += (bow * ((4 * (2 * j - 1)) + ((wave_at(q * 358 - now + j * 11000, model, value[TIMBRE]) * high) >> 14))) >> 14;
            if (i < 20 && value[FM_DEPTH] > 1000) y += (((sine(i * 31000 + (int)spin(ms, 120000)) * 3) >> 14) * value[FM_DEPTH]) >> 15;
            y = clamp(y, scene::TOP + 6, FLOOR);
            const bool on = since < 380u && scene::size(256 - q - (int)((since * 172u) >> 8)) < 14;
            const int x = 121 + ((i * 77) >> 4);                    // to 222 less a hand
            const int gap = i ? scene::size(y - was) : 0;
            const int extra = gap > 8 ? (gap > 32 ? 3 : (gap - 1) >> 3) : 0;    // a steep stretch gets dots between
            for (int k = extra; k >= 0; --k) {
                const int at = extra ? y - (((y - was) * k * (extra == 1 ? 128 : extra == 2 ? 85 : 64)) >> 8) : y, z = on && !k ? size + 2 : size;
                for (int e = 0; e < 2; ++e)
                    op1f_paint_box(canvas, (e ? 479 - x - (z >> 1) : x - (z >> 1)), at - (z >> 1), z, z,
                                   on || j == 1 ? WHITE : j == 2 ? (e ? LIGHT_BLUE : LIGHT_OCHRE) : MID);
            }
            was = y;
        }
    }
}

static void paint(void* canvas, u32 ms, u32 shift, u32 where, u32 how) {
    using namespace clawd;
    int value[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        value[i] = 0;
        if (op1f_param_heard(&op1f_card_clawd_braids, ASK, where, i, &value[i]) != 0) value[i] = 0;
        if (value[i] < 0) value[i] = 0;
    }
    if (heard != page.heard) { page.heard = heard; page.heard_at = ms; }
    if (begins != page.begins) { page.begins = begins; page.begun_at = ms; }
    int peak = 0;
    if (page.heard_at && ms - page.heard_at < 120u)
        for (u32 i = 0; i < (u32)HALF; ++i) {
            const int s = (int)(scope[i] >> 14), a = s < 0 ? -s : s;                   // four times the level, Q15
            if (a > peak) peak = a;
        }
    if (peak > 32767) peak = 32767;
    page.loud += (peak - page.loud) >> (peak > page.loud ? 1 : 3);
    const u32 since = page.begun_at ? ms - page.begun_at : 9999u;
    const int m = model_of(value[MODEL]);

    draw_wheel(value, m, ms, page.loud, since);
    typed_sheet(canvas, ms, since);
    cables(canvas, value, m, ms, page.loud, since);
    wheel.paint(canvas);

    // Each note makes Clawd spring off its crouch with its arms up and lean the other way, back upright as the note goes on.
    Pose pose;
    const int up = jump(pose, since, 12, 3, 80, 110);
    if (since < 700u) {
        const int far = since < 200u ? slowing(((int)since * 327) >> 8) : 256 - slowing(((int)(since - 200u) * 131) >> 8);
        lean(pose, begins & 1u ? far : -far, 3);
    }
    idle(pose, since, 3);
    pose.eyes = blink(ms) ? SHUT : since < 500u ? HAPPY : OPEN;
    body(canvas, 222, FLOOR - 30 - up, 3, pose);

    for (int e = 0; e < 2; ++e) {                              // the panel's own two labels, one on each wheel
        const char* const name = NAMES[e ? COLOR : TIMBRE];
        const int wide = screen::width(name, 1), x = (e ? 480 - Wheel::AT_X : Wheel::AT_X) - (wide >> 1);
        op1f_paint_box(canvas, x - 4, 133, wide + 8, 11, e ? BLUE : OCHRE);
        op1f_paint_text(canvas, x, 135, name, WHITE, 1);
    }

    screen::Text count;
    count.put("model ").put(m + 1).put(" of 47");
    clawd::header(canvas, "clawd braids", count.s, shift != 0, (how & (u32)OP1F_SHOWN_OFF) != 0);
    const u32 first = shift ? 4u : 0u;
    for (u32 k = 0; k < 4u; ++k) {
        screen::Text t;
        int fraction = 0;
        value_text(first + k, value[first + k], t, fraction);
        clawd::slot(canvas, k, NAMES[first + k], fraction, t.s);
    }
}

extern "C" void macroosc_frame(const Op1fFrame* now) OP1F_NAMED("macroosc_frame");
extern "C" void macroosc_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_clawd_braids, ASK, 0)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/macroosc.cpp", 1, "macro osc: the base did not take its page");
        }
    }
    if (!page.twice && &op1f_extra_engine_twice != 0) page.twice = op1f_extra_engine_twice(&op1f_card_clawd_braids, "clawd braids") ? 1u : 0u;
    const u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_clawd_braids && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, now->shift, where, how);
}

// The compiler writes a call to __muldi3 for a 64-bit multiply, and a pack has no compiler library: the loader would
// leave the pack out ("nobody offers the name it needs, ___muldi3"). This one is the pack's own, made of 32-bit
// multiplies of 16-bit halves, so that nothing in it asks for a 64-bit helper again.
#ifndef OP1F_HOST
extern "C" __attribute__((used)) long long __muldi3(long long a, long long b) {
    union Wide { long long whole; struct { unsigned low, high; } part; };   // the Blackfin keeps the low word first
    Wide x, y, out;
    x.whole = a;
    y.whole = b;
    const unsigned a0 = x.part.low & 0xffffu, a1 = x.part.low >> 16, b0 = y.part.low & 0xffffu, b1 = y.part.low >> 16;
    const unsigned p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    const unsigned mid = (p00 >> 16) + (p01 & 0xffffu) + (p10 & 0xffffu);
    out.part.low = (p00 & 0xffffu) | (mid << 16);
    out.part.high = p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16) + x.part.low * y.part.high + x.part.high * y.part.low;
    return out.whole;
}
#endif
