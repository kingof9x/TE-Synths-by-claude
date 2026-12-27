/* "sync delay" for the original OP-1 (op1r plugin): clean repeats in time with the OP-1's tempo.
 *   blue   time: 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4., 1/2 of a beat's tempo, one a click
 *          (t a triplet, . dotted). A new time fades in over 12 ms: no click, no pitch slide
 *   green  feedback: 0 .. 95 %
 *   white  spread: on the master, 0 repeats in the middle .. full bounces all the way left and right. The synth
 *          and drum effect buses are mono on the OP-1, so there it does nothing
 *   red    mix: 0 the sound as it came .. full repeats only
 *   Shift + the four knobs: how much of tape tracks 1 to 4 goes in, on the master effect (common/fx.h)
 * The sound is common/fxcore.h's delay, the same code as the OP-1 Field and OP-XY builds. Its lines live in the
 * position's scratch memory (176 KB): one line of 2.0 s on the synth and drum, two of 1.0 s on the master. A time
 * that does not fit (a half note under 60 bpm on the master) is halved until it does, so it stays in time.
 * The tempo is the OP-1's beat clock; before there is one, 120 bpm.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/fx.h"

typedef struct { fxc_delay delay; uint8_t ready; } sd_state;
static sd_state sd[3];
static fx_seen sd_seen[3];
static fx_sends sd_sends;                                  /* the master's: how much of each tape track it hears */
extern const op1_fx_t FX_syncdelay;

static void sd_init(int pos) { fx_sends_register(&FX_syncdelay); sd[pos % 3].ready = 0; }

static void sd_start(sd_state *s, int pos, int two)
{
    short *m = (short *)op1_fx_scratch(pos);
    if (two) fxc_delay_start(&s->delay, m, m + FX_SCRATCH_SAMPLES / 2, FX_SCRATCH_SAMPLES / 2);
    else fxc_delay_start(&s->delay, m, FXC_NULL, FX_SCRATCH_SAMPLES);
    s->ready = (uint8_t)(1 + two);
}

static void sd_run(int pos, int16_t *l, int16_t *r, const int16_t *p)
{
    sd_state *s = &sd[pos % 3];
    const int two = r != 0;
    int a[OP1_FX_BLOCK], b[OP1_FX_BLOCK];
    op1_beat_t clock;
    if (s->ready != 1 + two) sd_start(s, pos, two);
    const unsigned tick = fx_tick_q8(&clock);
    const unsigned time = fxc_frames(tick, fxc_length_ticks[fx_list(p, 0, FXC_LENGTHS)], s->delay.left.size);
    const int feedback = (op1_fx_param_q15(p, 1) * 31130) >> 15, spread = op1_fx_param_q15(p, 2), mix = op1_fx_param_q15(p, 3);
    fx_hear(&sd_seen[pos % 3], l, r);
    sd_seen[pos % 3].tick = tick;
    for (int i = 0; i < OP1_FX_BLOCK; i++) { a[i] = l[i]; b[i] = two ? r[i] : 0; }
    if (two) fx_hold_back(&sd_sends, pos % 3, a, b);
    fxc_delay_block(&s->delay, a, two ? b : FXC_NULL, OP1_FX_BLOCK, time, feedback, spread + (spread >> 14), 1);
    if (mix == 0) return;                                  /* the sound as it came */
    for (int i = 0; i < OP1_FX_BLOCK; i++) {
        l[i] = fx_mix(l[i], a[i], mix + (mix >> 14));
        if (two) r[i] = fx_mix(r[i], b[i], mix + (mix >> 14));
    }
}
static void sd_render(int pos, int16_t *buf, const int16_t *p) { sd_run(pos, buf, 0, p); }
static void sd_render_stereo(int pos, int16_t *l, int16_t *r, const int16_t *p) { sd_run(pos, l, r, p); }

const op1_fx_t FX_syncdelay = { sd_init, sd_render, { OP1_PRESS_LIST(FXC_LENGTHS), OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE },
                                sd_render_stereo };

/* ---- the screen (GUI thread): Clawd claps, and its echoes stand in a row to the right: one small Clawd a repeat,
 * as far apart as the time is long, each dimmer by the feedback; on the master the left repeats stand above and
 * the right ones below as far as the spread. Clawd claps when a sound comes in, and each echo hops when its repeat
 * sounds. ---- */
static fx_ear sd_ear;

static void sd_screen_init(void *scr) { (void)scr; fx_sends_register(&FX_syncdelay); }

static void sd_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "time", "feedback", "spread", "mix" };
    static const uint8_t *const shade[5] = { CW_WHITE, CW_GREY, CW_DIM, CW_FAINT, CW_FAINT };
    const int pos = fx_screen_pos();
    int16_t k[4];
    op1_fx_knobs_live(k);
    const int length = op1_fx_list(k[0], FXC_LENGTHS) < 0 ? 0 : op1_fx_list(k[0], FXC_LENGTHS) % FXC_LENGTHS;
    const int ticks = fxc_length_ticks[length], feedback = (k[1] * 31130) >> 15;
    fx_listen(&sd_ear, &sd_seen[pos], dt);
    const uint32_t since = fx_since(&sd_ear), every = fx_ticks_ms(sd_seen[pos].tick, (uint32_t)ticks);
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    fx_floor(r);
    const int apart = 32 + ((ticks * 60) >> 8), rise = pos == OP1_FX_MASTER ? (15 * k[2]) >> 15 : 0;
    if (rise > 1) { cw_str(r, 311, 56 - rise, "L", 1, CW_DIM); cw_str(r, 311, 56 + rise, "R", 1, CW_DIM); }
    int level = 9830 + ((22937 * k[3]) >> 15);
    for (int n = 0; n < 8; n++) {
        const int x = 104 + n * apart;
        if (x + 28 > 308 || level < 1000) break;
        int up = 0;
        for (int q = 0; q < FX_STARTS; q++) {
            const uint32_t age = sd_ear.ms - sd_ear.at[q], due = (uint32_t)(n + 1) * every;
            if (sd_ear.at[q] && age >= due && age < due + 140u) up = 3;
        }
        fx_small(r, x, 52 + (n & 1 ? rise : -rise), 2, shade[level > 22000 ? 0 : level > 11000 ? 1 : level > 5500 ? 2 : 3], up);
        level = (level * feedback) >> 15;
    }
    cw_pose p = { 0 };
    p.eyes = (int8_t)(since < 140u ? CW_EYES_HAPPY : cw_blink(sd_ear.ms / 16) ? CW_EYES_SHUT : CW_EYES_OPEN);
    if (since < 140u) p.arm_l = p.arm_r = 2;               /* a clap */
    cw_clawd(r, 24, 58, 4, &p);

    char val[4][16];
    cw_put(val[0], fxc_length_name[length]);
    cw_pct(val[1], feedback);
    if (pos == OP1_FX_MASTER) cw_pct(val[2], k[2]); else cw_put(val[2], "mono");
    cw_pct(val[3], k[3]);
    const int16_t fill[4] = { (int16_t)(length * 32767 / (FXC_LENGTHS - 1)), k[1], pos == OP1_FX_MASTER ? k[2] : 0, k[3] };
    fx_frame_draw(r, pos, "clawd syncdelay", fxc_length_name[length], lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_syncdelay = { sd_screen_init, sd_screen_update };
