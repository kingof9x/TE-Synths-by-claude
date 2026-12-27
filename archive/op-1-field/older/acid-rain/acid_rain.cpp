// acid rain: a TB-303 voice for the OP-1 Field, as an open-field level 9/10 synth engine.
//
// The sound is acid-rain's (https://github.com/frankoooooooo/acid-rain, MIT), which is
// Robin Schmidt's Open303 (MIT) in fixed point; see NOTICE. engine.h holds acid-rain's
// voice almost unchanged. This file is the OP-1 side, written after open-field's
// examples/pluck (MIT):
//   - acid_rain_render: one voice's block on the audio thread. acid-rain renders 64 frames
//     at 44,100 Hz (the same 1.45 ms as the unit's 128 frames at 88,200 Hz), and a 4-point
//     midpoint interpolator doubles them to 128. So every coefficient keeps acid-rain's
//     meaning and only half the frames go through the filter, for the cycle budget.
//   - acid_rain_frame: the page on T1, painting the eight values as the sound plays them.
//
// The audio thread follows docs/level-9.md: no call into the base or firmware, no
// division (engine.h's `divide` is shifts and subtractions), no floating point, no 64-bit
// multiply (q31.h's multiply is one Blackfin+ instruction on the unit), every frame of
// `out` written. The unit applies the amp envelope, velocity gain, glide and play mode.
//
// Values, in the unit's numbers: cutoff 0..1000 (220 Hz..5.6 kHz), reso, env mod and
// decay 0..100 (decay 0.2 s..2.0 s); with shift: accent and slide 0 off, 1 on, 2 auto;
// ph 20..70 (pH 2.0..7.0); dew 0..100. Accent on auto: notes at velocity 100 and up, or
// the rain. Slide on auto: a note started while another key is held (legato), or the
// drizzle (pH).
//
// The shared state (the line's clock, the rain) lives in this pack's static data, as in
// open-field's examples/fold: one engine sound at a time, so it does not say it can play
// twice (op1f_extra_engine_twice).

#include "build_r6e_card.h"
#include "engine.h"

typedef unsigned int u32;
using opxy::i32;

extern "C" const Op1fCard op1f_card_acid_rain OP1F_NAMED("op1f_card_acid_rain");

enum { VALUES = 8, FRAMES = 128, HALF = 64, ASK = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52, OWNERS = 1 + 8 * 6 };
enum { CUTOFF = 0, RESO = 1, ENVMOD = 2, DECAY = 3, ACCENT = 4, SLIDE = 5, PH = 6, DEW = 7 };

// One voice's working memory (the recipe's voice_bytes): acid-rain's voice, the
// upsampler's last three input frames and the 44.1 kHz block.
struct State {
    acidrain::Voice voice;
    i32 history[3];
    u32 held;           // this voice's key is down
    i32 half[HALF];
};
static_assert(sizeof(State) <= 512, "a voice's memory is 512 bytes, as the recipe says");

static acidrain::Shared shared;   // acid-rain's state shared by every voice
static u32 held_keys;              // a bit per voice whose key is down
static u32 calls;                  // render calls, to notice a newest note that stopped rendering
static u32 last_call[OWNERS];

// A value in the unit's numbers to acid-rain's Q31 knob.
static i32 to_q31(u32 index, int value) {
    if (value < 0) value = 0;
    switch (index) {
    case CUTOFF: return value >= 1000 ? 0x7fffffff : value * 2147483;          // 0..1000
    case ACCENT:
    case SLIDE: return value <= 0 ? 0 : value == 1 ? 0x40000000 : 0x7fffffff;  // off, on, auto
    case PH: value -= 20; return value <= 0 ? 0 : value >= 50 ? 0x7fffffff : value * 42949672;  // 20..70
    default: return value >= 100 ? 0x7fffffff : value * 21474836;               // 0..100
    }
}

static void silence(int* out) {
    for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
}

extern "C" void acid_rain_render(const Op1fVoiceBlock* now) OP1F_NAMED("acid_rain_render");
extern "C" void acid_rain_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    State* s = (State*)now->state;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || s == 0 || now->slot > 7u || now->voice > 5u) {
        silence(out);
        return;
    }
    const u32 owner = 1u + now->slot * 6u + now->voice, bit = 1u << now->voice;
    if (now->events & (u32)OP1F_VOICE_FRESH) {               // handed anew: forget what it held
        acidrain::initialize(s->voice, shared, owner);
        acidrain::destroy(s->voice, shared, owner);
        s->history[0] = s->history[1] = s->history[2] = 0;
        s->held = 0;
        held_keys &= ~bit;
    }
    bool legato = false;
    if (now->events & (u32)OP1F_VOICE_BEGINS) {
        legato = (held_keys & ~bit) != 0 || s->held;          // another key still down: a legato note
        acidrain::start(s->voice, shared, owner);
        s->held = 1;
        held_keys |= bit;
    }
    if (now->events & (u32)OP1F_VOICE_ENDS) {
        s->held = 0;
        held_keys &= ~bit;
    }
    // The newest note keeps acid-rain's clock. Once it has not rendered for a while (its
    // release ended), the next voice to render takes the clock over.
    last_call[owner] = ++calls;
    if (shared.ticker && shared.ticker < (u32)OWNERS && calls - last_call[shared.ticker] > 24u) shared.ticker = 0;

    i32 values[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) values[i] = to_q31(i, now->values[i]);
    u32 step = now->step;                                    // at 88,200 Hz: twice it at 44,100 Hz
    if (step >= 0x40000000u) step = 0x3fffffffu;             // above a quarter of 88.2 kHz nothing is left to hear
    const bool hard = now->velocity >= (100 << 24);
    acidrain::render(s->voice, shared, owner, s->half, values, step << 1, hard, legato);

    // 64 frames at 44.1 kHz to 128 at 88.2 kHz, two frames late: every other output frame
    // is an input frame, and the ones between are the 4-point midpoint (-1, 9, 9, -1) / 16.
    // Every input frame is under 2^30, so no sum here overflows.
    i32 a = s->history[0], b = s->history[1], c = s->history[2];
    const i32* in = s->half;
    for (u32 i = 0; i < (u32)HALF; ++i) {
        const i32 d = in[i];
        out[2 * i] = b;
        out[2 * i + 1] = ((b + c) >> 4) * 9 - ((a + d) >> 4);
        a = b; b = c; c = d;
    }
    s->history[0] = a; s->history[1] = b; s->history[2] = c;
}

// ---------------------------------------------------------------- the page (display thread)

static const unsigned COLOURS[4] = {OP1F_COLOUR(0x3c, 0x60, 0x87), OP1F_COLOUR(0x8a, 0x65, 0x3c), OP1F_COLOUR(0xa2, 0xa4, 0xa6), OP1F_COLOUR(0xe5, 0x28, 0x17)};
static const unsigned NAME_GREY = OP1F_COLOUR(0xa2, 0xa4, 0xa6);
static const unsigned DARK_GREY = OP1F_COLOUR(0x37, 0x3d, 0x42);
static const int MIDDLES[4] = {60, 180, 300, 420};
static const char NAMES[VALUES][8] = {"cutoff", "reso", "env mod", "decay", "accent", "slide", "ph", "dew"};
static const char CHOICES[3][5] = {"off", "on", "auto"};
// The cutoff in Hz and the decay in hundredths of a second at 33 points of their values.
static const unsigned short CUTOFF_HZ[33] = {220, 243, 269, 298, 330, 365, 404, 447, 494, 547, 605, 669, 741, 819, 907, 1003, 1110,
                                             1228, 1359, 1503, 1664, 1841, 2037, 2253, 2493, 2759, 3052, 3377, 3737, 4134, 4574, 5061, 5600};
static const unsigned char DECAY_CS[33] = {20, 21, 23, 25, 27, 29, 31, 33, 36, 38, 41, 44, 47, 51, 55, 59, 63,
                                           68, 73, 78, 84, 91, 97, 105, 112, 121, 130, 140, 150, 161, 173, 186, 200};
enum { TOP_Y = 24, TOP_SCALE = 3, TOP_NAME_Y = 52, RULE_Y = 74, LOW_Y = 96, LOW_SCALE = 2, LOW_NAME_Y = 118, RULE_X = 16, RULE_WIDE = 448 };

static volatile u32 shown_where, shown_how;
static struct { u32 stood, refusal_said; } page;

extern "C" void acid_rain_shown(unsigned where, unsigned how) OP1F_NAMED("acid_rain_shown");
extern "C" void acid_rain_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// Writes n in decimal, by subtraction (nothing is divided); answers the end.
static char* put_number(char* out, int n) {
    if (n < 0) { *out++ = '-'; n = -n; }
    char digits[12];
    u32 d = 0, u = (u32)n;
    do {
        u32 tens = 0;
        while (u >= 10u) { u -= 10u; ++tens; }
        digits[d++] = (char)('0' + u);
        u = tens;
    } while (u && d < 11u);
    while (d) *out++ = digits[--d];
    *out = 0;
    return out;
}
static char* put_text(char* out, const char* text) {
    while (*text) *out++ = *text++;
    *out = 0;
    return out;
}
// A whole number and a tenth: 55 -> "5.5".
static void put_tenths(char* out, int n) {
    int whole = 0;
    while (n >= 10) { n -= 10; ++whole; }
    out = put_number(out, whole);
    *out++ = '.';
    put_number(out, n);
}
// A value read across a 33-point table, `value` 0..`span` (span 1000 or 100).
static int across(const unsigned short* hz, const unsigned char* cs, int value, int span) {
    if (value < 0) value = 0;
    if (value > span) value = span;
    const int q = span == 1000 ? (value * 4195) >> 7 : (value * 20972) >> 6;   // value / span, Q15: 32 steps of 1024
    const int index = q >> 10, fraction = q & 1023;
    if (index >= 32) return hz ? hz[32] : cs[32];
    const int x = hz ? hz[index] : cs[index], y = hz ? hz[index + 1] : cs[index + 1];
    return x + (((y - x) * fraction + 512) >> 10);   // rounded
}

static void format(char* text, u32 index, int value) {
    switch (index) {
    case CUTOFF: {
        const int hz = across(CUTOFF_HZ, 0, value, 1000);
        if (hz < 1000) put_text(put_number(text, hz), "hz");
        else {
            int tenths = 0, rest = hz + 50;   // rounded to a tenth of a kHz
            while (rest >= 100) { rest -= 100; ++tenths; }
            put_tenths(text, tenths);
            put_text(text + (tenths >= 100 ? 4 : 3), "k");
        }
        break;
    }
    case DECAY: {
        const int cs = across(0, DECAY_CS, value, 100);
        int whole = 0, rest = cs;
        while (rest >= 100) { rest -= 100; ++whole; }
        char* p = put_number(text, whole);
        *p++ = '.';
        if (rest < 10) *p++ = '0';
        put_text(put_number(p, rest), "s");
        break;
    }
    case ACCENT:
    case SLIDE: put_text(text, CHOICES[value < 0 ? 0 : value > 2 ? 2 : value]); break;
    case PH: put_tenths(text, value < 20 ? 20 : value > 70 ? 70 : value); break;
    default: put_number(text, value); break;
    }
}

static void centred(void* canvas, int middle, int y, const char* text, unsigned colour, int scale) {
    int n = 0;
    while (text[n]) ++n;
    op1f_paint_text(canvas, middle - (((6 * n - 1) * scale) >> 1), y, text, colour, scale);
}

static void paint(void* canvas, u32 where, u32 how) {
    char text[16];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        int value = 0;
        if (op1f_param_heard(&op1f_card_acid_rain, ASK, where, i, &value) == 0) format(text, i, value);
        else { text[0] = '-'; text[1] = 0; }
        const u32 top = i < 4u;
        const int middle = MIDDLES[i & 3u];
        centred(canvas, middle, top ? TOP_Y : LOW_Y, text, COLOURS[i & 3u], top ? TOP_SCALE : LOW_SCALE);
        centred(canvas, middle, top ? TOP_NAME_Y : LOW_NAME_Y, NAMES[i], NAME_GREY, 1);
    }
    op1f_paint_box(canvas, RULE_X, RULE_Y, RULE_WIDE, 1, DARK_GREY);
    if (how & (u32)OP1F_SHOWN_OFF) centred(canvas, 240, 150, "switched off", COLOURS[3], 1);
}

extern "C" void acid_rain_frame(const Op1fFrame* now) OP1F_NAMED("acid_rain_frame");
extern "C" void acid_rain_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_acid_rain, ASK, 0)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "acid_rain.cpp", 1, "acid rain: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    const u32 how = shown_how, where = shown_where;
    if (now->page == &op1f_card_acid_rain && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, where, how);
}
