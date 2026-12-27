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
// The page: Clawd between two paisley ornaments with the wave running round inside them, over a sheet of typed characters.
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

// The page is after the art printed on the panel of the module the sound comes from: grey ornaments, lace, dotted lines
// and teal and pink labels, drawn anew (paisley.h), over a sheet of typed characters.
const unsigned TEAL = OP1F_COLOUR(0x00, 0x9a, 0xa0), PINK = OP1F_COLOUR(0xd8, 0x36, 0x5d);

// One ornament, drawn once a picture and shown twice: as it is at the left, as its mirror image at the right.
struct Ornament {
    enum { W = 164, H = 132, MIDDLE_X = 82, MIDDLE_Y = 66, COLOURS = 8, AT_X = 100, AT_Y = 36 };   // AT_: where it stands on the screen
    enum { NOTHING, INK_DIM, INK_MID, INK_GREY, INK_LIGHT, INK_WHITE, INK_TEAL, INK_PINK };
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
    int x_of(int x, int y) const { return (MIDDLE_X << 4) + ((x * c - y * s) >> 14); }
    int y_of(int x, int y) const { return (MIDDLE_Y << 4) + ((x * s + y * c) >> 14); }
    void dot(int x, int y, int size, int ink) {
        for (int r = y; r < y + size; ++r) {
            if ((unsigned)r >= (unsigned)H) continue;
            for (int q = x; q < x + size; ++q)
                if ((unsigned)q < (unsigned)W) at[r][q] = (unsigned char)ink;
            if (x < left[r]) left[r] = (short)(x < 0 ? 0 : x);
            if (x + size > right[r]) right[r] = (short)(x + size > W ? W : x + size);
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
    void layer(int which, int size, int ink) {
        int px = 0, py = 0;
        for (int i = 0; i < PAISLEY_POINTS; ++i) {
            const short* p = PAISLEY_AT[which][i];
            const int x = x_of(p[0], p[1]), y = y_of(p[0], p[1]);
            if (i) line(px, py, x, y, size, ink);
            px = x;
            py = y;
        }
    }
    // Whether a character at (x, y) of the screen would show through it.
    bool covers(int x, int y) const {
        const int r = y - AT_Y + 3, q = (x < 240 ? x : 474 - x) - AT_X + MIDDLE_X;
        return (unsigned)r < (unsigned)H && q + 6 > left[r] && q < right[r];
    }
    void paint(void* canvas) const {
        static const unsigned short INK[COLOURS] = {
            0, (unsigned short)clawd::DIM, (unsigned short)clawd::MID, (unsigned short)clawd::GREY, (unsigned short)clawd::LIGHT,
            (unsigned short)clawd::WHITE, (unsigned short)TEAL, (unsigned short)PINK};
        for (int y = 0; y < H; y += 3) {
            clawd::clear_dots();
            bool any = false;
            for (int r = 0; r < 3 && y + r < H; ++r) {
                unsigned short* row = clawd::dots.at + r * 480;
                for (int x = left[y + r]; x < right[y + r]; ++x) {
                    const u32 k = at[y + r][x];
                    if (!k) continue;
                    row[AT_X - MIDDLE_X + x] = row[479 - AT_X + MIDDLE_X - x] = INK[k];
                    any = true;
                }
            }
            if (any) op1f_paint_block(canvas, 0, AT_Y + y, 480, 3, clawd::dots.at, 480, 0);
        }
    }
};
CLAWD_WORDS static Ornament ornament;

// The wave runs round inside the ornament. The model gives it its turns and its overtone, timbre how high that stands,
// color a second wave in pink and the eyes in the middle, fm depth shakes it at the fm ratio, bits step its height, rate
// how long it holds one, and the sound's own level makes it swell. Drift rocks the whole ornament.
static void draw_ornament(const int* value, int model, u32 ms, int loud, u32 since) {
    using namespace clawd;
    Ornament& o = ornament;
    o.clear(((sine(spin(ms, 8000)) * (600 + ((value[DRIFT] * 2400) >> 15))) >> 14));
    const int struck = since < 320u ? (int)(since * PAISLEY_LACE) >> 8 : 99;           // the hit runs along the lace
    static const signed char RING[7][2] = {{5, 0}, {3, 4}, {-1, 5}, {-4, 2}, {-4, -2}, {-1, -5}, {3, -4}};
    for (int i = 0; i < PAISLEY_LACE; ++i) {
        const int x = o.x_of(PAISLEY_RING[i][0], PAISLEY_RING[i][1]) >> 4, y = o.y_of(PAISLEY_RING[i][0], PAISLEY_RING[i][1]) >> 4;
        const bool hit = i <= struck && i > struck - 5;
        for (int k = 0; k < 7; ++k) o.dot(x + RING[k][0], y + RING[k][1], hit ? 2 : 1, hit ? Ornament::INK_WHITE : Ornament::INK_GREY);
        o.dot(x - 1, y - 1, 2, hit ? Ornament::INK_WHITE : ((i + (int)(ms >> 8)) & 3) == 0 ? Ornament::INK_TEAL : Ornament::INK_GREY);
    }
    const int bright = 2 + ((loud * 5) >> 15);
    for (int i = 0; i < PAISLEY_TICKS; ++i) {
        const short* p = PAISLEY_TICK[i];
        const bool on = ((i - (int)(ms >> 6)) & 7) < bright;
        o.line(o.x_of(p[0], p[1]), o.y_of(p[0], p[1]), o.x_of(p[2], p[3]), o.y_of(p[2], p[3]), 1, on ? Ornament::INK_LIGHT : Ornament::INK_DIM);
    }
    o.layer(PAISLEY_EDGE, 2, Ornament::INK_LIGHT);
    o.layer(PAISLEY_RIM, 1, Ornament::INK_GREY);
    o.layer(PAISLEY_HEART, 1, Ornament::INK_GREY);
    for (int i = 1; i < PAISLEY_POINTS; i += 3) {                 // two strings of beads, a light running along each
        const bool on = ((i - (int)(ms >> 5)) & 15) < 3;
        const short *p = PAISLEY_AT[PAISLEY_BEADS][i], *q = PAISLEY_AT[PAISLEY_INNER][i];
        o.dot(o.x_of(p[0], p[1]) >> 4, o.y_of(p[0], p[1]) >> 4, 2, on ? Ornament::INK_WHITE : Ornament::INK_PINK);
        if (i & 1) o.dot(o.x_of(q[0], q[1]) >> 4, o.y_of(q[0], q[1]) >> 4, 2, on ? Ornament::INK_WHITE : Ornament::INK_TEAL);
    }

    const int eyes = 4 + ((value[COLOR] * 6) >> 15), apart = (int)udiv((PAISLEY_POINTS - 22) << 8, (u32)eyes);
    for (int e = 0; e < eyes; ++e) {
        const int i = 12 + ((e * apart + (apart >> 1)) >> 8);
        const short *u = PAISLEY_AT[PAISLEY_SEED_OUT][i], *v = PAISLEY_AT[PAISLEY_SEED_IN][i];
        const int mx = (u[0] + v[0]) >> 1, my = (u[1] + v[1]) >> 1, lx = (u[0] - v[0]) >> 1, ly = (u[1] - v[1]) >> 1;
        int px = 0, py = 0;
        for (int k = 0; k <= 8; ++k) {
            const int a = sine(k * 8192 + 16384), b = (sine(k * 8192) * 7) >> 4;
            const int x = mx + ((lx * a - ly * b) >> 14), y = my + ((ly * a + lx * b) >> 14);
            const int qx = o.x_of(x, y), qy = o.y_of(x, y);
            if (k) o.line(px, py, qx, qy, 1, e & 1 ? Ornament::INK_GREY : Ornament::INK_TEAL);
            px = qx;
            py = qy;
        }
        o.dot((o.x_of(mx, my) >> 4) - 1, (o.y_of(mx, my) >> 4) - 1, 2, Ornament::INK_LIGHT);
    }

    const int turns = (3 + (int)udiv((u32)model * 5u, 47u)) * 745, overtone = 2 + (model & 3);     // 745: 1 / 88 of a turn
    const int high = (56 + ((value[TIMBRE] * 170) >> 15)) * (90 + ((loud * 166) >> 15)) >> 8;     // Q4 pixels
    const int hold = 1 + (((32767 - value[RATE]) * 7 + 16384) >> 15), ratio = 256 + ((value[FM_RATIO] * 2048) >> 15);
    const u32 step = 1u + (u32)(((32767 - value[BITS]) * 95) >> 15), over = udiv(65536u, step) + 1u;      // Q4 pixels
    for (int pass = value[COLOR] > 3000 ? 0 : 1; pass < 2; ++pass) {
        int px = 0, py = 0, height = 0, count = 0;
        for (int i = 0; i < PAISLEY_POINTS; ++i) {
            if (count == 0) {
                const int along = i * 745;
                const int turn = i * turns + (int)spin(ms, 25000) + (pass ? 0 : 20000)
                               + ((sine(((along * ratio) >> 8) - (int)spin(ms, 60000)) * (value[FM_DEPTH] >> 2)) >> 13);
                int w = (sine(turn) * 11 + ((sine(turn * overtone) * (value[TIMBRE] >> 7)) >> 5)) >> 4;       // about Q14
                w = (w * high) >> 14;
                if (!pass) w = (w * value[COLOR]) >> 15;
                w = (w * sine((along >> 1) & 32767)) >> 14;                       // nothing at the tail's two ends
                height = (int)(((u32)(w + 2048) * over) >> 16) * (int)step - 2048;
            }
            if (++count >= hold) count = 0;
            const short *p = PAISLEY_AT[PAISLEY_WAVE][i], *n = PAISLEY_OUT[i];
            const int x = p[0] + ((n[0] * height) >> 8), y = p[1] + ((n[1] * height) >> 8);
            const int qx = o.x_of(x, y), qy = o.y_of(x, y);
            if (i) o.line(px, py, qx, qy, pass ? 3 : 1, pass ? Ornament::INK_WHITE : Ornament::INK_PINK);
            px = qx;
            py = qy;
        }
    }
}

// The sheet behind: characters, denser and lighter where slow swells and each note's ring pass over them, and a woven
// strip along the top.
static void typed_sheet(void* canvas, u32 ms, u32 since) {
    using namespace clawd;
    static const char RAMP[12] = " .:-=+*o%#@";
    field.clear();
    const int ring = since < 640u ? (int)(since * 180u) >> 8 : -999;
    const int a = spin(ms, 11650), b = spin(ms, 8060);
    for (int r = 1; r < Field::ROWS; ++r) {
        const int dy = r * 8 - 68, tide = sine(r * 4900 - b);
        for (int c = 0; c < Field::COLUMNS; ++c) {
            const int dx = c * 6 - 237;
            int v = 28 + ((((sine(c * 2160 + a) * tide) >> 14) * 26) >> 14);
            const int from = scene::far(dx, (dy * 3) >> 1) - ring;
            if (from > -20 && from < 20) v += ((20 - scene::size(from)) * (640 - (int)since)) >> 6;
            const int k = v >> 4;
            if (k <= 0 || ornament.covers(c * 6, 28 + r * 8)) continue;
            field.put(c, r, RAMP[k > 10 ? 10 : k], v > 120 ? 3 : v > 70 ? 2 : v > 44 ? 1 : 0);
        }
    }
    const int along = (int)(ms >> 8);
    for (int c = 0; c < Field::COLUMNS; ++c) {                    // twelve and a knot: the strip runs in from both sides
        const int q = c < 40 ? c : 79 - c;
        const bool lit = since < 320u && scene::size(39 - q - ((int)since >> 3)) < 3;
        const int k = (int)((u32)(q * 5042) >> 16) * 13;
        const bool knot = q - k == 12;
        field.put(c, 0, knot ? 'o' : c < 40 ? '>' : '<', lit ? 5 : knot ? 4 : ((q - along) & 3) == 0 ? 2 : 1);
    }
    static const unsigned INKS[Field::COLOURS] = {DIM, DIM, MID, GREY, LIGHT, TEAL};
    field.paint(canvas, 0, 28, INKS);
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

    draw_ornament(value, m, ms, page.loud, since);
    typed_sheet(canvas, ms, since);
    ornament.paint(canvas);

    // Each note makes Clawd spring off its crouch with its arms up and lean the other way, back upright as the note goes on.
    Pose pose;
    const int up = jump(pose, since, 12, 6, 80, 110);
    if (since < 700u) {
        const int far = since < 200u ? slowing(((int)since * 327) >> 8) : 256 - slowing(((int)(since - 200u) * 131) >> 8);
        lean(pose, begins & 1u ? far : -far, 6);
    }
    idle(pose, since, 6);
    pose.eyes = blink(ms) ? SHUT : since < 500u ? HAPPY : OPEN;
    op1f_paint_box(canvas, 195 + (pose.sway >> 1), 81 - up, 90, 61 + up, BLACK);
    body(canvas, 204, 80 - up, 6, pose);

    screen::Text count;
    count.put("model ").put(m + 1).put(" of 47");
    clawd::header(canvas, "clawd braids", count.s, shift != 0, (how & (u32)OP1F_SHOWN_OFF) != 0);
    const u32 first = shift ? 4u : 0u;
    for (u32 k = 0; k < 4u; ++k) {
        screen::Text t;
        int fraction = 0;
        value_text(first + k, value[first + k], t, fraction);
        clawd::slot(canvas, k, NAMES[first + k], fraction, t.s);
        if (!shift && (k == (u32)TIMBRE || k == (u32)COLOR)) {      // the panel's own two labels
            const int x = 16 + 116 * (int)k;
            op1f_paint_box(canvas, x - 4, 164, screen::width(NAMES[k], 1) + 7, 11, k == (u32)TIMBRE ? TEAL : PINK);
            op1f_paint_text(canvas, x, 166, NAMES[k], WHITE, 1);
        }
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
