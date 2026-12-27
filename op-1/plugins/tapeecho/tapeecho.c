/* "clawd tape echo" for the original OP-1 (op1r plugin): a tape echo in time with the OP-1's tempo.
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

/* ---- the screen (GUI thread): the tape has got out. The machine at the left whips it over in an arc to a heap that
 * never lies still, as deep as the feedback. Clawd stands on the heap, whirls a loop of it overhead, and is thrown up
 * by every sound. The sound runs down the tape as a bright bulge: to the heap in the time the echo takes, then down one
 * coil of it a repeat, dimmer by the feedback. Tone colours the tape: brown dark, tan open, blue thin. ---- */
static fx_ear te_ear;
static const uint8_t TE_BROWN[4] = { 0x8A, 0x65, 0x3C, 0xFF }, TE_UMBER[4] = { 0x5C, 0x43, 0x27, 0xFF }, TE_TAN[4] = { 0xC9, 0xA2, 0x71, 0xFF },
                     TE_SKY[4] = { 0x7A, 0xA4, 0xCC, 0xFF }, TE_DEEP[4] = { 0x3C, 0x60, 0x87, 0xFF }, TE_EDGE[4] = { 0x14, 0x0E, 0x08, 0xFF };
enum { TE_X = 202, TE_HALF = 116, TE_TOP = 20, TE_SOUTH = 107, TE_BENDS = 23, TE_RAD = 1304 };

static struct {
    int pile, rows, kick, slow, haze, bright, y;            /* the heap; kick: 256 as a sound comes in, dying away */
    int32_t run, wave_a, wave_b, wave_k;
    uint32_t run_q8, reel_q8;                               /* how far the tape and the spools have run: 256ths of an angle */
} te_heap;
typedef struct { int x, y; } te_dot;
typedef struct { int row, share, half, lift, ring, loops; int32_t phase; } te_coil;

static int te_bell(int x) { const int u = (x - TE_X) * 256 / TE_HALF; return fx_held(256 - u * u / 256, 0, 256); }
static int te_wobble(int x)                                 /* in 256ths of a pixel */
{ return fx_sin(x * 48 + te_heap.wave_a) * 3 + fx_sin(x * 86 - te_heap.wave_b) * 2 + fx_sin(x * 68 + te_heap.wave_k) * te_heap.kick / 48; }
static int te_crest(int x)
{
    const int up = te_bell(x);
    return TE_SOUTH - 3 - te_heap.pile * up / 256 * (2048 + te_heap.slow) / 2048 - te_wobble(x) * up / 65536;
}
/* one coil of the heap, from its feet (row 0) up: `along` runs 0 to 256 from one end to the other */
static te_coil te_coil_of(int r, uint32_t ms)
{
    te_coil c;
    c.row = r;
    c.share = r * 256 / te_heap.rows;
    c.half = 108 - 108 * c.share / 512;
    c.lift = te_heap.pile * (26 + c.share) / 256;
    c.ring = (te_heap.pile * 3 / (te_heap.rows * 4) + 6) * (1024 + fx_sin(r * 3000 + fx_turn(ms, 600))) / 1024;
    c.loops = c.share > 128 ? 3 : 4;
    c.phase = (r & 1 ? te_heap.run : -te_heap.run) + r * 2217;
    return c;
}
static te_dot te_at(const te_coil *c, int along)
{
    te_dot d;
    const int e = c->row & 1 ? 256 - along : along;
    const int32_t a = e * 32 * c->loops + c->phase;
    const int ring = c->ring + c->ring * te_heap.kick / 256 * fx_sin(e * 46 + c->row * TE_RAD) / 512;
    d.x = TE_X - c->half + 2 * c->half * e / 256 + fx_sin(a + 2048) * ring / 128 + fx_sin(along * 46 + c->row * TE_RAD - te_heap.run) * 3 / 256;
    d.x = fx_held(d.x, 3, 316);
    const int up = te_bell(d.x);
    d.y = TE_SOUTH - 4 - c->lift * (64 + up * 3 / 4) / 256 - ring * 5 / 8 + fx_sin(a) * ring / 256 - te_wobble(d.x) * c->share / 65536;
    d.y = fx_held(d.y, TE_TOP, TE_SOUTH - 3);
    return d;
}
/* the tape's flight from the machine's slot (from) over to the heap (to) */
static te_dot te_from, te_to;
static int te_high;
static te_dot te_fly(int along)
{
    te_dot d;
    const int arch = along * (256 - along) / 64;
    d.x = te_from.x + (te_to.x - te_from.x) * along / 256 + fx_sin(along * 41 - te_heap.run * 3 / 2) * 5 / 256 * along / 256;
    d.y = te_from.y + (te_to.y - te_from.y) * along / 256 - te_high * arch / 256 + fx_sin(along * 56 - 3 * te_heap.run) * 3 / 256 * arch / 256;
    d.y = fx_held(d.y, TE_TOP + 1, TE_SOUTH - 3);
    return d;
}
static te_dot te_path(const te_coil *c, int along) { return c ? te_at(c, along) : te_fly(along); }
/* tape along a coil, or along the flight (0): a dark edge under it, then the tape */
static void te_ribbon(void *r, const te_coil *c, int bends, const uint8_t *tape)
{
    te_dot at[TE_BENDS + 1];
    for (int i = 0; i <= bends; i++) at[i] = te_path(c, i * 256 / bends);
    for (int i = 1; i <= bends; i++) cw_ln(r, at[i - 1].x, at[i - 1].y, at[i].x, at[i].y, 5, TE_EDGE);
    for (int i = 1; i <= bends; i++) cw_ln(r, at[i - 1].x, at[i - 1].y, at[i].x, at[i].y, 3, tape);
}
/* a sound on its way down the tape: a bright bulge with a tail */
static void te_bulge(void *r, const te_coil *c, int along, int strong)
{
    for (int i = 3; i >= 0; i--) {
        const int e = along - i * 9, z = (i ? 6 - i : 9) * (140 + strong * 154 / 256) / 256;
        if (e < 0) continue;
        const te_dot d = te_path(c, e);
        cw_box(r, d.x - z / 2, d.y - z / 2, z, z, fx_grey(i > 1 ? strong / 2 : strong < 128 ? 128 : strong));
    }
}
/* the haze over the heap, which thumps with each sound, and the machine's own dots */
static void te_row(int y) { te_heap.y = y; }
static int te_dots(int x)
{
    if (x < 84 && te_heap.y < 84) return te_heap.y < 30 ? 150 : 100;
    if (te_heap.y > te_heap.haze + 24) return 0;
    return fx_held((108 - fx_far((x - TE_X) * 5 / 8, te_heap.y - te_heap.haze) * 3 / 2) * te_heap.bright / 256, 0, 256);
}
/* a spool: as much tape on it as `wound` (0 .. 256), its three spokes at `turn` */
static void te_spool(void *r, int cx, int cy, int wound, int32_t turn, const uint8_t *tape)
{
    cw_box(r, cx - 10, cy - 15, 20, 30, CW_BLACK);
    cw_box(r, cx - 15, cy - 10, 30, 20, CW_BLACK);
    cw_ring(r, cx, cy, 14, 14, 12, CW_Q(1), CW_GREY);
    const int R = 6 + wound * 5 / 256;
    cw_ring(r, cx, cy, R, R, 12, CW_Q(4), tape);
    for (int q = 0; q < 3; q++) {
        const int32_t a = turn + q * 2731;
        cw_lnq(r, CW_Q(cx) + fx_sin(a + 2048) * 4, CW_Q(cy) + fx_sin(a) * 4, CW_Q(cx) + fx_sin(a + 2048) * 18, CW_Q(cy) + fx_sin(a) * 18, CW_Q(1), CW_WHITE);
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

    const uint8_t *tape = tone < 13100 ? TE_BROWN : tone > 19700 ? TE_SKY : TE_TAN, *deep = tone < 13100 ? TE_UMBER : tone > 19700 ? TE_DEEP : TE_BROWN;
    const uint32_t step = (uint32_t)(dt > 0 && dt < 200 ? dt : 16);
    te_heap.run_q8 += step * 333824u / (260u + every / 2u);     /* a radian in 260 ms and half a repeat */
    te_heap.reel_q8 += step * 333824u / (60u + every * 3u / 8u);
    te_heap.run = (int32_t)(te_heap.run_q8 >> 8 & 8191u);
    const int32_t turn = (int32_t)(te_heap.reel_q8 >> 8);
    te_heap.kick = fx_fade(since, 170u);
    te_heap.pile = 12 + ((feedback * 37) >> 15);
    te_heap.rows = 2 + ((feedback * 3 + 16384) >> 15);
    te_heap.slow = fx_sin(fx_turn(ms, 900));
    te_heap.wave_a = fx_turn(ms, 420);
    te_heap.wave_b = fx_turn(ms, 310);
    te_heap.wave_k = (int32_t)((since < 4000u ? since : 4000u) * 29u);
    const int top = te_crest(TE_X), wound = 256 - ((feedback * 180) >> 15);
    te_heap.haze = top - 11;
    te_heap.bright = 141 + te_heap.kick * 141 / 256;
    /* the machine shakes when a sound goes in */
    const int mx = 4 + fx_sin((int32_t)(ms * 93u)) * te_heap.kick / 40000, my = 30 + te_heap.kick / 200;
    fx_dots(r, 0, 320, TE_TOP, TE_SOUTH, te_row, te_dots);
    te_spool(r, mx + 21, my + 19, wound, turn, tape);
    te_spool(r, mx + 57, my + 19, 306 - wound, turn + turn / 8, tape);
    cw_box(r, mx + 16, my + 39, 47, 9, CW_BLACK);
    for (int i = 0; i < 7; i++) cw_box(r, mx + 18 + i * 6, my + 41, 4, 5, i * 36 < te_heap.kick ? (i > 4 ? CW_RED : FX_LIGHT) : CW_DIM);

    /* the coils behind Clawd */
    te_coil coil[6];
    const int behind = te_heap.rows * 141 / 256;
    for (int q = 0; q < te_heap.rows; q++) coil[q] = te_coil_of(q, ms);
    for (int q = 1; q <= behind; q++) te_ribbon(r, &coil[q], TE_BENDS, q & 1 ? tape : deep);

    /* Clawd on the heap, and the loop it whirls */
    cw_pose p = { 0 };
    p.phones = 1;
    const int up = since < 420u;
    int off_ground = 0;
    if (up) {
        const cw_hop h = cw_jump((int)since / 16, 20, 15);
        off_ground = h.up;
        p.squash = h.squash;
        p.arm_l = p.arm_r = 3;
        p.eyes = CW_EYES_HAPPY;
    } else {
        const int swing = fx_sin(fx_turn(ms, 170)) / 128;
        p.arm_l = (int8_t)(1 + swing);
        p.arm_r = (int8_t)(1 - swing);
        p.eyes = (int8_t)(cw_blink(ms / 16) ? CW_EYES_SHUT : CW_EYES_OPEN);
    }
    p.lean = (int8_t)(fx_sin(fx_turn(ms, 350)) * 3 / 256);
    const int cx = TE_X - 18 + fx_sin(fx_turn(ms, 700)) * 11 / 256;
    const int cy = fx_held(top - 19 - off_ground, TE_TOP + 9, TE_SOUTH - 30);
    cw_clawd(r, cx, cy, 3, &p);
    const int32_t whirl = fx_turn(ms, 230);
    const int wide = 26 + te_heap.kick * 8 / 256, lx = cx + 18, ly = fx_held(cy - 8, TE_TOP + 6, 100);
    te_dot was = { 0, 0 };
    for (int i = 0; i <= 18; i++) {
        const int32_t a = i * 455 + whirl;
        const te_dot is = { lx + fx_sin(a + 2048) * (wide + fx_sin(3 * i * 455 + whirl) * 3 / 256) / 256, ly + (fx_sin(a) * 5 + fx_sin(2 * i * 455 + whirl)) / 256 };
        if (i) cw_ln(r, was.x, was.y, is.x, is.y, 2, fx_sin(a) < 0 ? deep : tape);
        was = is;
    }
    cw_ln(r, cx + 40, cy + (up ? 3 : 10), lx + fx_sin(whirl + 2048) * wide / 256, ly + fx_sin(whirl) * 5 / 256, 2, tape);

    /* the coils in front, and the flight over */
    for (int q = behind + 1; q < te_heap.rows; q++) te_ribbon(r, &coil[q], TE_BENDS, q & 1 ? tape : deep);
    te_ribbon(r, &coil[0], TE_BENDS, tape);
    te_from.x = mx + 80; te_from.y = my + 28;
    te_to.x = TE_X - 7; te_to.y = top;
    te_high = 17 + fx_sin(fx_turn(ms, 480)) * 8 / 256 + te_heap.kick * 6 / 256;
    te_ribbon(r, 0, 14, tape);
    cw_box(r, mx + 77, my + 23, 6, 10, since < 140u ? CW_RED : CW_GREY);

    /* each sound on its way */
    for (int n = 0; n < FX_STARTS; n++) {
        if (!te_ear.at[n]) continue;
        uint32_t age = ms - te_ear.at[n];
        int level = 32767;
        for (int trip = 0; trip <= te_heap.rows && level > 2000; trip++) {
            if (age < every) {
                const te_coil *c = trip ? &coil[te_heap.rows - trip] : 0;
                te_bulge(r, c, (int)(age * 256u / every), level >> 7);
                if (trip && age < 260u) {                       /* sparks where a repeat sets off */
                    const te_dot d = te_at(c, 0);
                    const int open = (int)age * (128 + (level >> 7)) / 2900;
                    for (int i = 0; i < 6; i++) {
                        const int x = d.x + fx_sin(4096 + i * 819 + 2048) * open / 256, y = d.y + fx_sin(4096 + i * 819) * open / 256;
                        if (x > 1 && x < 316 && y > TE_TOP) cw_box(r, x, y, 2, 2, fx_grey(level >> 7));
                    }
                }
                break;
            }
            age -= every;
            level = (level * feedback) >> 15;
        }
    }
    /* snippets of tape in the air after a sound */
    if (since < 900u)
        for (unsigned i = 0; i < 6u; i++) {
            const int far = (int)(since * 73u / 256u), aim = (int)cw_hash(te_ear.last, i) - 128;
            const int x = TE_X + aim * far * 80 / 32768, y = top - 65 * far / 256 * (384 - far * 346 / 256) / 256;
            const int32_t a = fx_turn(ms, 90) + (int32_t)i * TE_RAD;
            const int dx = fx_sin(a + 2048) * 3 / 256, dy = fx_sin(a) * 3 / 256;
            if (y > TE_TOP + 3 && y < TE_SOUTH - 3) cw_ln(r, x - dx, y - dy, x + dx, y + dy, 2, i & 1u ? tape : deep);
        }

    char val[4][16];
    cw_put(val[0], fxc_length_name[length]);
    cw_pct(val[1], feedback);
    cw_put(val[2], tone < 13100 ? "dark" : tone > 19700 ? "thin" : "open");
    cw_pct(val[3], k[3]);
    const int16_t fill[4] = { (int16_t)(length * 32767 / (FXC_LENGTHS - 1)), k[1], k[2], k[3] };
    fx_frame_draw(r, pos, "clawd tape echo", fxc_length_name[length], lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_tapeecho = { te_screen_init, te_screen_update };
