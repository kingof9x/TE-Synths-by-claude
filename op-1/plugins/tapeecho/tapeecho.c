/* "tape echo" for the original OP-1 (op1r plugin): a tape echo in time with the OP-1's tempo.
 *   blue   time: 1/32, 1/16t, 1/16, 1/8t, 1/16., 1/8, 1/4t, 1/8., 1/4, 1/4., 1/2, one a click. A new time is slid
 *          to, as a tape machine changes speed: the repeats bend in pitch on the way
 *   green  feedback: 0 .. 98 %. The loop soft-clips, so a lot of it thickens instead of clipping
 *   white  tone: what each trip round the loop does to a repeat. Low dark (the top goes, down to about 400 Hz),
 *          the middle open, high thin (the bottom goes, up to about 1.2 kHz)
 *   red    mix: 0 the sound as it came .. full echo only
 *   Shift + the four knobs: how much of tape tracks 1 to 4 goes in, on the master effect (common/fx.h)
 * The tape's speed wanders a little by itself (wow and flutter), more audible on each repeat.
 * The sound is common/fxcore.h's echo, the same code as the OP-1 Field and OP-XY builds: one line in the middle
 * (on the master both sides hear it alike), 2.0 s of the position's scratch memory.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/fx.h"

typedef struct { fxc_echo echo; uint8_t ready; } te_state;
static te_state te[3];
static fx_seen te_seen[3];
static fx_sends te_sends;                                  /* the master's: how much of each tape track it hears */
extern const op1_fx_t FX_tapeecho;

static void te_init(int pos) { fx_sends_register(&FX_tapeecho); te[pos % 3].ready = 0; }

static void te_run(int pos, int16_t *l, int16_t *r, const int16_t *p)
{
    te_state *s = &te[pos % 3];
    int a[OP1_FX_BLOCK], b[OP1_FX_BLOCK];
    op1_beat_t clock;
    if (!s->ready) { fxc_echo_start(&s->echo, (short *)op1_fx_scratch(pos), FX_SCRATCH_SAMPLES); s->ready = 1; }
    const unsigned tick = fx_tick_q8(&clock);
    const unsigned time = fxc_frames(tick, fxc_length_ticks[fx_list(p, 0, FXC_LENGTHS)], FX_SCRATCH_SAMPLES - FXC_ECHO_MARGIN);
    const int feedback = (op1_fx_param_q15(p, 1) * 32112) >> 15, tone = op1_fx_param_q15(p, 2), mix = op1_fx_param_q15(p, 3);
    fx_hear(&te_seen[pos % 3], l, r);
    te_seen[pos % 3].tick = tick;
    for (int i = 0; i < OP1_FX_BLOCK; i++) { a[i] = l[i]; b[i] = r ? r[i] : 0; }
    if (r) fx_hold_back(&te_sends, pos % 3, a, b);
    fxc_echo_block(&s->echo, a, r ? b : FXC_NULL, OP1_FX_BLOCK, time, feedback, tone, 1);
    if (mix == 0) return;
    for (int i = 0; i < OP1_FX_BLOCK; i++) {
        l[i] = fx_mix(l[i], a[i], mix + (mix >> 14));
        if (r) r[i] = fx_mix(r[i], a[i], mix + (mix >> 14));
    }
}
static void te_render(int pos, int16_t *buf, const int16_t *p) { te_run(pos, buf, 0, p); }
static void te_render_stereo(int pos, int16_t *l, int16_t *r, const int16_t *p) { te_run(pos, l, r, p); }

const op1_fx_t FX_tapeecho = { te_init, te_render, { OP1_PRESS_LIST(FXC_LENGTHS), OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE },
                               te_render_stereo };

/* ---- the screen (GUI thread): Clawd, in headphones, at a tape machine. The tape runs from the left reel down past
 * the record head, along a loop as long as the time, past the play head and up to the right reel. Each sound that
 * comes in is a mark on the tape at the record head; it reaches the play head when its repeat sounds, then goes
 * round again, dimmer by the feedback. Tone colours the tape: green dark, white open, blue thin. ---- */
static fx_ear te_ear;

static void te_reel(void *r, int cx, int cy, int wound, int32_t turn, const uint8_t *tape)
{
    const int R = 9 + ((wound * 8) >> 8);
    cw_ring(r, cx, cy, R, R, 16, CW_Q(2), tape);
    cw_ring(r, cx, cy, 19, 19, 20, CW_Q(1), CW_GREY);
    for (int q = 0; q < 3; q++) {
        const int32_t a = turn + q * 2731;
        cw_lnq(r, CW_Q(cx) + op1_sin((a + 2048) & 8191) * 3 / 32, CW_Q(cy) + op1_sin(a & 8191) * 3 / 32,
               CW_Q(cx) + op1_sin((a + 2048) & 8191) * 7 / 32, CW_Q(cy) + op1_sin(a & 8191) * 7 / 32, CW_Q(1), CW_WHITE);
    }
}

static void te_screen_init(void *scr) { (void)scr; fx_sends_register(&FX_tapeecho); }

static void te_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "time", "feedback", "tone", "mix" };
    const int pos = fx_screen_pos();
    int16_t k[4];
    op1_fx_knobs_live(k);
    const int length = op1_fx_list(k[0], FXC_LENGTHS) % FXC_LENGTHS, ticks = fxc_length_ticks[length];
    const int feedback = (k[1] * 32112) >> 15, tone = k[2];
    fx_listen(&te_ear, &te_seen[pos], dt);
    const uint32_t since = fx_since(&te_ear), every = fx_ticks_ms(te_seen[pos].tick, (uint32_t)ticks), ms = te_ear.ms;
    op1_screen_draw(scr, dt);
    void *r = op1_raster();

    fx_floor(r);
    const uint8_t *tape = tone < 13100 ? CW_GREEN : tone > 19700 ? CW_BLUE : CW_WHITE;
    const int left_x = 152, right_x = 286, reel_y = 44, record_x = 172, deck = 84;
    const int loop = 28 + ((ticks * 66) >> 8), play_x = record_x + loop;
    const int32_t turn = (int32_t)((ms * (uint32_t)(4 + ((192 - ticks) >> 5))) & 8191u);
    te_reel(r, left_x, reel_y, 256 - ((feedback * 200) >> 15), turn, tape);
    te_reel(r, right_x, reel_y, 56 + ((feedback * 200) >> 15), turn + 1100, tape);
    cw_ln(r, left_x - 13, reel_y + 12, record_x, deck, 1, tape);
    cw_ln(r, record_x, deck, play_x, deck, 1, tape);
    cw_ln(r, play_x, deck, right_x + 13, reel_y + 12, 1, tape);
    cw_box(r, record_x - 3, deck + 2, 6, 6, CW_RED);
    cw_box(r, play_x - 3, deck + 2, 6, 6, CW_BLUE);
    int played = 0;
    for (int n = 0; n < FX_STARTS; n++) {
        if (!te_ear.at[n]) continue;
        uint32_t age = ms - te_ear.at[n];
        int level = 32767;
        for (int trip = 0; trip < 6 && level > 2500; trip++) {
            if (age < every) {
                const int tall = level > 16000 ? 6 : level > 8000 ? 4 : 3;
                cw_box(r, record_x + (int)(age * (uint32_t)loop / every) - 1, deck - tall, 3, tall, level > 16000 ? CW_WHITE : CW_GREY);
                if (trip > 0 && age < 110u) played = 1;
                break;
            }
            age -= every;
            level = (level * feedback) >> 15;
        }
    }
    if (played) cw_box(r, play_x - 5, deck, 10, 2, CW_WHITE);

    cw_pose p = { 0 };
    p.phones = 1;
    p.arm_r = 1;                                            /* a hand on the machine */
    p.eyes = (int8_t)(since < 120u ? CW_EYES_HAPPY : cw_blink(ms / 16) ? CW_EYES_SHUT : CW_EYES_OPEN);
    p.lean = (int8_t)(op1_sin((int32_t)((ms * 3u) & 8191u)) * 3 / 32768);     /* swaying with the tape's wander */
    p.squash = (int8_t)(since < 120u ? 2 : 0);              /* a nod */
    cw_clawd(r, 40, 58, 4, &p);

    char val[4][16];
    cw_put(val[0], fxc_length_name[length]);
    cw_pct(val[1], feedback);
    cw_put(val[2], tone < 13100 ? "dark" : tone > 19700 ? "thin" : "open");
    cw_pct(val[3], k[3]);
    const int16_t fill[4] = { (int16_t)(length * 32767 / (FXC_LENGTHS - 1)), k[1], k[2], k[3] };
    fx_frame_draw(r, pos, "clawd tape echo", fxc_length_name[length], lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_tapeecho = { te_screen_init, te_screen_update };
