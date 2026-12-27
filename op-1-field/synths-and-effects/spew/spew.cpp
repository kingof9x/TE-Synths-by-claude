// spew for the OP-1 Field: an effect in the unit's own lists of effects (a sound's, shift and T3, and the master's
// on the mixer), through level 8 of open-field's base. It changes no place of the firmware and names no address of
// it. MIT, this repository.
//
// A short feedback delay, its two sides feeding each other, soft-clipped inside the loop. On every step of the
// tempo its time jumps, with no fade, to one drawn at random: a few milliseconds (a metallic ring) or a 32nd or
// 16th note (a stutter in time). After the punch-in effect of the same name in Callum's ACD-TRP app.
//
//   chaos     the blue knob: how often a step draws a ring instead of a stutter (20 to 80 in a hundred), and the
//             ring's pitch (its 6, 11 and 15 ms times 0.55 to 1.45). 50 when picked
//   feedback  the second knob: 0.45 to 0.88 round the loop. 55
//   rate      the third knob: the step, one of fifteen from 1/1 to 1/128 of the tempo (dotted and triplet too). 1/16
//   mix       the red knob: 0 the sound as it came (bit for bit). At 100 the dry sound ducks to 58 hundredths and
//             the effect comes in at 85, as in the app. 100
//   shift     and the four knobs: how much of tape tracks 1 to 4 goes into the effect, as the master's (fx.h). 100 each
// The effect's own key is the punch-in: switched on (T3 on its page) the input opens over 18 ms; switched off it
// closes over 65 ms, the feedback drops to 0.42, the dry sound is whole again and what is in the loop rings out.
// Once that is silent the effect does nothing.
//
// What differs from the app: the stutters are exactly a 32nd and a 16th (there chaos scaled them too, so they left
// the beat); the unit hands an effect the tempo but not where the beat is, so the steps are counted from the
// moment the effect is switched on, which steps at once; the key latches (the base has no held-key effect).
// The sound is fxcore.h's spew. Working memory: 128 KiB a place.
// On the audio thread: no allocation, no file, no call, nothing divided, no 64-bit product.
#include "build_r6e_card.h"
#include "fx.h"
#include "spewscene.h"

using namespace clawd;

enum { ASK = 0, VALUES = 4 };
enum { CHAOS = 0, FEEDBACK = 1, RATE = 2, MIX = 3 };
enum { STATE_BYTES = 131072, HEAD_BYTES = 256, LINE = (STATE_BYTES - HEAD_BYTES) / 4 };
static_assert(sizeof(fxc_spew) <= HEAD_BYTES && (int)LINE > (int)FXC_SPEW_LONGEST, "the head fits, and the lines hold the longest stutter");

extern "C" const Op1fCard op1f_card_clawd_spew OP1F_NAMED("op1f_card_clawd_spew");

static fx::Scratch scratch;
static fx::Seen seen;
static fx::Sends sends;                                 // the master's, the one place the four sends work
static fx::Turns turns;
static volatile u32 peak;                              // the loudest sample put out since the page last looked, Q15

extern "C" void spew_process(const Op1fEffectBlock* now) OP1F_NAMED("spew_process");
extern "C" void spew_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)fx::BLOCK_LEVEL_8 || now->state == 0) return;
    fxc_spew* spew = (fxc_spew*)now->state;
    short* lines = (short*)now->state + HEAD_BYTES / 2;
    if (now->fresh) fxc_spew_start(spew, lines, lines + LINE, LINE);
    const u32 on = now->on;
    if (!on && fxc_spew_silent(spew)) { spew->was_on = 0; return; }
    const int* v = now->values;
    const int chaos = fx::q15(fx::held(v[CHAOS], 0, 100)), feedback = fx::q15(fx::held(v[FEEDBACK], 0, 100));
    const u32 mix = fx::gain(fx::held(v[MIX], 0, 100));
    const u32 frames = now->frames > (u32)fx::FRAMES ? (u32)fx::FRAMES : now->frames;
    int* left = now->left;
    int* right = now->right;
    const u32 loud = fx::take(scratch, left, right, frames);
    fx::hold_back(sends, scratch, now, frames, now->fresh != 0);
    fxc_spew_block(spew, scratch.left, scratch.right, scratch.level, frames, fx::tick_q8(now->period), fxc_rate_ticks[fx::held(v[RATE], 0, FXC_RATES - 1)],
                   chaos > 32767 ? 32767 : chaos, feedback > 32767 ? 32767 : feedback, (int)on, FXC_STEP_FREE);
    if (mix != 0) {
        const u32 duck = (mix * 27525u) >> 16;            // 0.42 of the mix
        for (u32 i = 0; i < frames; ++i) {
            const u32 keep = (u32)fx::UNITY - ((duck * (u32)scratch.level[i]) >> 15);
            left[i] = fx::add(fx::scaled(left[i], keep), fx::scaled(scratch.left[i] << 16, mix));
            right[i] = fx::add(fx::scaled(right[i], keep), fx::scaled(scratch.right[i] << 16, mix));
        }
    }
    if (now->place == seen.where) {
        u32 most = peak;
        for (u32 i = 0; i < frames; ++i) {
            const int l = left[i] >> 16, r = right[i] >> 16;
            const u32 a = (u32)(l < 0 ? -l : l), b = (u32)(r < 0 ? -r : r);
            if (a > most) most = a;
            if (b > most) most = b;
        }
        peak = most;
        seen.period = now->period;
        if (loud > seen.loud) seen.loud = loud;
        seen.time = spew->time;
        seen.steps = spew->steps;
        seen.held = (u32)spew->level;
    }
}

// ---------------------------------------------------------------- the page, on the display thread

extern "C" void spew_shown(unsigned where, unsigned how) OP1F_NAMED("spew_shown");
extern "C" void spew_shown(unsigned where, unsigned how) {
    seen.where = where;
    seen.how = how;
}

static const char* const NAMES[VALUES] = {"chaos", "feedback", "rate", "mix"};

static void ss_box(void* canvas, int x, int y, int w, int h, int colour) {
    static const unsigned INK[] = {BLACK, ORANGE, WHITE, LIGHT_OCHRE, RED, OCHRE, WHITE, LIGHT_BLUE, BLUE, DIM, FAINT, MID, OP1F_COLOUR(0x8f, 0x2f, 0x22)};
    op1f_paint_box(canvas, x, y, w, h, INK[colour]);
}
#include "spewdraw.h"

// The scene stands between the title and the knobs, rows 32 to 153. The room for what flies is the page's own.
static const ss_look LOOK = {480, 32, 154, 10, 36, 6, 2, 4, 7, 26, 160};
enum { PLACES = 56 };
static struct { u32 stood, ms; ss_scene scene; ss_part parts[PLACES]; } page;

// The big Clawd stands side on and spews what the effect does out of its mouth, open as wide as the sound is loud:
// blocks for a stutter, once a repeat, and sparks for a ring. Some of them, and the small Clawds among them, are gone
// from one spot and there at another, and a small Clawd's landing opens a tunnel of frames behind it all. With every
// knob past three quarters the picture starts to tear. Switched off, Clawd shuts its eyes and smokes.
static void paint(void* canvas, u32 ms, u32 where, u32 how, bool shift) {
    int value[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        value[i] = 0;
        op1f_param_heard(&op1f_card_clawd_spew, ASK, where, i, &value[i]);
    }
    const bool off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    const int chaos = fx::held(value[CHAOS], 0, 100), feedback = fx::held(value[FEEDBACK], 0, 100), rate = fx::held(value[RATE], 0, FXC_RATES - 1);
    const u32 time = seen.time ? seen.time : 2756u;
    const bool ring = time < 1200u;
    const u32 period = seen.period ? seen.period : 60211200u;                    // 120 bpm until the sound says
    ss_sound heard;
    heard.chaos = fx::q15(chaos) >> 5;
    heard.feedback = fx::q15(feedback) >> 5;
    heard.on = !off;
    heard.steps = seen.steps;
    heard.delay_ms = (int)((time * 743u) >> 15);
    heard.step_ms = (int)fx::ticks_ms(period, fxc_rate_ticks[rate]);
    heard.ring = ring;
    heard.level = (int)peak;
    peak = 0;
    ss_run(&page.scene, page.parts, PLACES, &heard, page.ms ? (int)(ms - page.ms > 100u ? 100u : ms - page.ms) : 0);
    page.ms = ms;
    const int heat = ss_least(ss_least(ss_heat(heard.chaos), ss_heat(heard.feedback)),
                              ss_least(ss_heat((rate * 4682) >> 6), ss_heat(fx::q15(fx::held(value[MIX], 0, 100)) >> 5)));
    ss_draw(canvas, &LOOK, &page.scene, page.parts, PLACES, !off, heat);

    screen::Text tag;
    if (ring) tag.put("ring ").fixed((int)((time * 7431u) >> 15), 1).put(" ms");
    else tag.put("stutter ").put(time > 4000u ? "1/16" : "1/32");
    clawd::header(canvas, "clawd spew", tag.s, shift, off);
    if (shift) { fx::send_slots(canvas, &op1f_card_clawd_spew, ASK, where); return; }
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        screen::Text t;
        if (i == (u32)RATE) t.put(fxc_rate_name[rate]);
        else t.put(value[i]).put("%");
        clawd::slot(canvas, i, NAMES[i], i == (u32)RATE ? (int)udiv((u32)rate << 10, (u32)(FXC_RATES - 1)) : (int)udiv((u32)fx::held(value[i], 0, 100) << 10, 100u), t.s);
    }
}

extern "C" void spew_frame(const Op1fFrame* now) OP1F_NAMED("spew_frame");
extern "C" void spew_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)fx::FRAME_LEVEL_4) return;
    if (!page.stood && op1f_page_stand_in(&op1f_card_clawd_spew, ASK, 0)) page.stood = 1;
    const u32 how = seen.how, where = seen.where;
    turns.apply(&op1f_card_clawd_spew, ASK, where);
    if (now->page == &op1f_card_clawd_spew && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, now->ms | 1u, where, how, now->shift != 0);
}

// Shift and a knob on the page: how much of that tape track the effect hears. Everything else is the unit's.
extern "C" int spew_input(const Op1fInput* e) OP1F_NAMED("spew_input");
extern "C" int spew_input(const Op1fInput* e) { return turns.note(e); }
