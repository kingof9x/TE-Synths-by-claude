/* "clawd spew" for the original OP-1 (op1r plugin): a glitch delay that jumps on the beat, after the punch-in effect of
 * the same name in Callum's ACD-TRP app.
 * A short feedback delay, soft-clipped inside its loop. On every step of the OP-1's beat clock its time jumps, with
 * no fade, to one drawn at random: a few milliseconds (a metallic ring) or a 32nd or 16th note (a stutter in time).
 *   blue   chaos: how often a step draws a ring instead of a stutter (20 .. 80 %), and the ring's pitch (its 6, 11
 *          and 15 ms times 0.55 .. 1.45).  Press the blue knob: the punch-in. A press releases the effect (the
 *          input closes over 65 ms, the feedback drops to 0.42 and what is in the loop rings out), the next press
 *          brings it back (18 ms attack, and a step at once). It starts held
 *   green  feedback: 0.45 .. 0.88 round the loop
 *   white  rate: how often it steps, 15 rates from a whole bar (1/1) to 1/128, triplets (t) and dotted (.) among
 *          them, one a click
 *   red    mix: 0 the sound as it came. At full the dry sound ducks to 58 % and the effect comes in at 85 %
 *   Shift + the four knobs: how much of tape tracks 1 to 4 goes in, on the master effect (common/fx.h)
 * What differs from the app: the stutters are exactly a 32nd and a 16th (there chaos scaled them too, so they left
 * the beat); the steps follow the OP-1's beat clock while it runs, so they fall on the beat itself; the press
 * latches instead of being held; on the synth and drum (mono buses) the loop feeds itself, on the master its two
 * sides feed each other as in the app.
 * The sound is common/fxcore.h's spew, the same code as the OP-1 Field and OP-XY builds.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/fx.h"

static void ss_box(void *r, int x, int y, int w, int h, int colour)
{
    static const uint8_t tongue[4] = { 0x8F, 0x2F, 0x22, 0xFF };
    static const uint8_t *const ink[] = { CW_BLACK, CW_CLAWD, CW_WHITE, CW_GREEN, CW_RED, CW_GREY, CW_WHITE, CW_BLUE, CW_BLUE, CW_DIM, CW_FAINT, CW_GREY, tongue };
    cw_box(r, x, y, w, h, ink[colour]);
}
#include "../../common/spewdraw.h"

enum { SP_LINE = 20000 };                                   /* samples a line: the longest stutter is 16317 */
typedef struct { fxc_spew spew; int32_t at, next, beat; uint8_t ready, on; } sp_state;
static sp_state sp[3];
static fx_seen sp_seen[3];
static volatile uint32_t sp_tempo;                         /* the tempo, as fx_tick_q8 has it */
static fx_sends sp_sends;                                  /* the master's: how much of each tape track it hears */
extern const op1_fx_t FX_spew;

static void sp_init(int pos) { fx_sends_register(&FX_spew); sp[pos % 3].ready = 0; }

/* the loudest sample put out since the screen last looked: how wide Clawd's mouth is */
static void sp_loudest(fx_seen *seen, const int16_t *l, const int16_t *r)
{
    uint32_t most = seen->loud;
    for (int i = 0; i < OP1_FX_BLOCK; i++) {
        const uint32_t a = (uint32_t)(l[i] < 0 ? -l[i] : l[i]), b = r ? (uint32_t)(r[i] < 0 ? -r[i] : r[i]) : 0;
        if (a > most) most = a;
        if (b > most) most = b;
    }
    seen->loud = most;
}
static void sp_run(int pos, int16_t *l, int16_t *r, const int16_t *p)
{
    sp_state *s = &sp[pos % 3];
    const int two = r != 0;
    int a[OP1_FX_BLOCK], b[OP1_FX_BLOCK];
    short level[OP1_FX_BLOCK];
    op1_beat_t clock;
    if (s->ready != 1 + two) {
        short *m = (short *)op1_fx_scratch(pos);
        fxc_spew_start(&s->spew, m, two ? m + SP_LINE : FXC_NULL, SP_LINE);
        s->ready = (uint8_t)(1 + two);
        s->at = -1; s->next = 0; s->beat = 0; s->on = 0;
    }
    const unsigned tick = fx_tick_q8(&clock);
    const int ticks = fxc_rate_ticks[fx_list(p, 2, FXC_RATES)], on = !op1_fx_page[pos % 3][0];
    /* The step: from the beat clock while it runs, else counted from the tempo. Which step are we in, counting from
     * the tape's start while the clock follows the tape (so a whole bar steps on the bar), else from the press? */
    int step = FXC_STEP_FREE;
    if (clock.len > 0 && clock.step != 0) {
        const int32_t one = clock.len / 96, beat = clock.len >> 14, in = clock.len - clock.next;
        if (on && !s->on) s->beat = 0;
        else if (clock.next > s->next) s->beat++;
        s->next = clock.next;
        if (clock.follows_tape && beat > 0) {
            const int32_t from = clock.tape_pos - (in >> 14) + beat / 2;
            s->beat = from > 0 ? from / beat : 0;
        }
        const int32_t now = (s->beat * 96 + in / (one > 0 ? one : 1)) / ticks;
        step = now != s->at ? FXC_STEP_NOW : FXC_STEP_NONE;
        s->at = now;
    }
    const int chaos = op1_fx_param_q15(p, 0), feedback = op1_fx_param_q15(p, 1), mix = op1_fx_param_q15(p, 3);
    s->on = (uint8_t)on;
    for (int i = 0; i < OP1_FX_BLOCK; i++) { a[i] = l[i]; b[i] = two ? r[i] : 0; }
    if (two) fx_hold_back(&sp_sends, pos % 3, a, b);
    fxc_spew_block(&s->spew, a, two ? b : FXC_NULL, level, OP1_FX_BLOCK, tick, (unsigned)ticks, chaos, feedback, on, step);
    fx_seen *seen = &sp_seen[pos % 3];
    seen->time = s->spew.time; seen->steps = s->spew.steps; seen->held = (uint32_t)s->spew.level;
    sp_tempo = tick;
    if (mix == 0) { sp_loudest(seen, l, r); return; }
    const int m = mix + (mix >> 14), duck = (m * 13763) >> 15;        /* 0.42 of the mix */
    for (int i = 0; i < OP1_FX_BLOCK; i++) {
        const int keep = 32768 - ((duck * level[i]) >> 15);
        l[i] = op1_sat16((l[i] * keep) / 32768 + (a[i] * m) / 32768);
        if (two) r[i] = op1_sat16((r[i] * keep) / 32768 + (b[i] * m) / 32768);
    }
    sp_loudest(seen, l, r);
}
static void sp_render(int pos, int16_t *buf, const int16_t *p) { sp_run(pos, buf, 0, p); }
static void sp_render_stereo(int pos, int16_t *l, int16_t *r, const int16_t *p) { sp_run(pos, l, r, p); }

#ifdef OP1_HOST
unsigned spew_test_steps(int pos) { return sp[pos % 3].spew.steps; }      /* for the host test */
#endif
const op1_fx_t FX_spew = { sp_init, sp_render, { OP1_PRESS_LATCH, OP1_PRESS_NONE, OP1_PRESS_LIST(FXC_RATES), OP1_PRESS_NONE }, sp_render_stereo };

/* ---- the screen (GUI thread), common/spewdraw.h: the big Clawd stands side on and spews what the effect does out of
 * its mouth, open as wide as the sound is loud: blocks for a stutter, once a repeat, and sparks for a ring. Some of
 * them, and the small Clawds among them, are gone from one spot and there at another, and a small Clawd's landing
 * opens a tunnel of frames behind it all. With every knob past three quarters the picture starts to tear. Released,
 * Clawd shuts its eyes and smokes. The scene's rows are 20 .. 105. ---- */
enum { SP_PLACES = 30 };
static const ss_look sp_look = { 320, 20, 106, 7, 25, 4, 1, 3, 6, 23, 113 };
static ss_scene sp_scene;
static ss_part sp_parts[SP_PLACES];

static void sp_screen_init(void *scr) { (void)scr; fx_sends_register(&FX_spew); }

static void sp_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "chaos", "feedback", "rate", "mix" };
    const int pos = fx_screen_pos();
    int16_t k[4];
    op1_fx_knobs_live(k);
    const int rate = op1_fx_list(k[2], FXC_RATES) % FXC_RATES, off = op1_fx_page[pos][0] != 0;
    const uint32_t time = sp_seen[pos].time ? sp_seen[pos].time : 2756u;
    const int ring = time < 1200u;
    ss_sound heard;
    heard.chaos = cw_k(k[0]) >> 5;
    heard.feedback = cw_k(k[1]) >> 5;
    heard.on = !off;
    heard.steps = sp_seen[pos].steps;
    heard.delay_ms = (int)((time * 743u) >> 15);
    heard.step_ms = (int)fx_ticks_ms(sp_tempo, fxc_rate_ticks[rate]);
    heard.ring = ring;
    heard.level = (int)sp_seen[pos].loud;
    sp_seen[pos].loud = 0;
    ss_run(&sp_scene, sp_parts, SP_PLACES, &heard, dt > 0 && dt < 500 ? dt : 16);
    const int heat = ss_least(ss_least(ss_heat(heard.chaos), ss_heat(heard.feedback)), ss_least(ss_heat((rate * 4682) >> 6), ss_heat(cw_k(k[3]) >> 5)));
    op1_screen_draw(scr, dt);
    void *r = op1_raster();
    ss_draw(r, &sp_look, &sp_scene, sp_parts, SP_PLACES, !off, heat);

    char val[4][16], tag[24];
    if (off) cw_put(tag, "released");
    else if (ring) cw_put(cw_tenths(cw_put(tag, "ring "), (int32_t)(time * 100u / 441u)), "ms");
    else cw_put(cw_put(tag, "stutter "), time > 4000u ? "1/16" : "1/32");
    cw_pct(val[0], k[0]); cw_pct(val[1], k[1]); cw_put(val[2], fxc_rate_name[rate]); cw_pct(val[3], k[3]);
    const int16_t fill[4] = { k[0], k[1], (int16_t)(rate * 32767 / (FXC_RATES - 1)), k[3] };
    fx_frame_draw(r, pos, "clawd spew", tag, lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_spew = { sp_screen_init, sp_screen_update };
