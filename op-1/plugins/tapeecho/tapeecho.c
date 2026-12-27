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

/* ---- the screen (GUI thread): Clawd keeps a loop of tape going. One strand leaves the machine at the bottom, runs along
 * the floor and up over Clawd, who feeds it back in at the top in loops. The loops are alive: each grows and shrinks and
 * goes from round to wide to tall by itself, and a sound that comes through blows it open. A sound rides the strand all the
 * way round in the time the echo takes, and goes back in to be heard; then round again, dimmer by the feedback. Time takes
 * Clawd further from the machine, feedback adds loops. Tone colours the tape: dark green dark, green open, blue thin. ---- */
static fx_ear te_ear;
static const uint8_t TE_DARK[4] = { 0x00, 0x8A, 0x58, 0xFF }, TE_DEEP[4] = { 0x06, 0x2A, 0x1C, 0xFF }, TE_NIGHT[4] = { 0x1B, 0x3B, 0x60, 0xFF };
enum { TE_TOP = 20, TE_SOUTH = 107, TE_FLOOR = 102, TE_POINTS = 72, TE_LOOPS = 3 };

/* a sound on its way round: how far along the tape (0 .. 4096), and how strong it still is (0 .. 256) */
typedef struct { int along, strong; } te_sound;
/* the strand: a run of points from the machine's lower slot round to its upper one, and how far along each lies, px */
static struct { int16_t x[TE_POINTS], y[TE_POINTS], far[TE_POINTS]; int count; } te_tape;
static struct { int cx, cy, glow, ring, ringing, y; uint32_t ms; uint8_t hill[41]; } te_room;
static uint32_t te_reel_q8;

static void te_put(int x, int y)
{
    const int n = te_tape.count;
    if (n >= TE_POINTS) return;
    x = fx_held(x, 4, 315); y = fx_held(y, TE_TOP + 3, TE_FLOOR - 2);
    te_tape.far[n] = (int16_t)(n ? te_tape.far[n - 1] + fx_far(x - te_tape.x[n - 1], y - te_tape.y[n - 1]) : 0);
    te_tape.x[n] = (int16_t)x;
    te_tape.y[n] = (int16_t)y;
    te_tape.count++;
}
/* a curve on from the last point, pulled towards b and c on its way to d */
static void te_curve(int bx, int by, int cx, int cy, int dx, int dy, int steps)
{
    const int ax = te_tape.x[te_tape.count - 1], ay = te_tape.y[te_tape.count - 1];
    for (int i = 1; i <= steps; i++) {
        const int q = i * 64 / steps, u = 64 - q, a = u * u * u, b = 3 * u * u * q, c = 3 * u * q * q, d = q * q * q;
        te_put((a * ax + b * bx + c * cx + d * dx) >> 18, (a * ay + b * by + c * cy + d * dy) >> 18);
    }
}
/* the place `v` px along the strand */
static void te_at(int v, int *x, int *y)
{
    int i = 1;
    while (i < te_tape.count - 1 && te_tape.far[i] < v) i++;
    const int wide = te_tape.far[i] - te_tape.far[i - 1], part = wide > 0 ? fx_held(v - te_tape.far[i - 1], 0, wide) * 256 / wide : 0;
    *x = te_tape.x[i - 1] + (te_tape.x[i] - te_tape.x[i - 1]) * part / 256;
    *y = te_tape.y[i - 1] + (te_tape.y[i] - te_tape.y[i - 1]) * part / 256;
}
/* its points a to b: a black edge where they pass over other tape, then the tape */
static void te_strip(void *r, int a, int b, int edge, const uint8_t *tape)
{
    if (edge) for (int i = a + 1; i <= b; i++) cw_ln(r, te_tape.x[i - 1], te_tape.y[i - 1], te_tape.x[i], te_tape.y[i], 6, CW_BLACK);
    for (int i = a + 1; i <= b; i++) cw_ln(r, te_tape.x[i - 1], te_tape.y[i - 1], te_tape.x[i], te_tape.y[i], 4, tape);
}
/* the sounds on it between its points a and b, and dark ticks across it, which show it running */
static void te_running(void *r, int a, int b, int run, const uint8_t *dark, const te_sound *sound, int sounds)
{
    const int all = te_tape.far[te_tape.count - 1], from = te_tape.far[a], to = te_tape.far[b];
    int x, y;
    for (int v = from + 28 - (from + 28000 - run) % 28; v < to; v += 28) { te_at(v, &x, &y); cw_box(r, x - 1, y - 1, 2, 2, dark); }
    for (int n = 0; n < sounds; n++) {
        const int v = sound[n].along * all / 4096, strong = sound[n].strong;
        if (v < from || v >= to) continue;
        for (int i = 3; i >= 0; i--) {
            const int e = v - i * 6, z = (i ? 5 - i / 2 : 8) * (150 + strong * 106 / 256) / 256;
            if (e < from) continue;
            te_at(e, &x, &y);
            cw_box(r, x - z / 2, y - z / 2, z, z, fx_grey(i ? strong * 5 / 8 : strong < 128 ? 128 : strong));
        }
    }
}
/* The room, in halftone: it glows round Clawd, rolls in hills, and every sound sends a ring out through it. The machine's
 * case is dots too. */
static void te_row(int y) { te_room.y = y; }
static int te_dots(int x)
{
    const int y = te_room.y;
    if (x < 91 && y > 24 && y < 91) return y < 33 ? 140 : (x > 7 && x < 87 && y < 78) ? 0 : 60;
    const int from = fx_far((x - te_room.cx) * 184 / 256, y - te_room.cy), over = fx_size(from - te_room.ring);
    int v = 45 + fx_held(150 - from * 2, 0, 256) * te_room.glow / 256;
    if (over < 9) v += (9 - over) * te_room.ringing / 8;
    const int deep = y - te_room.hill[x >> 3];
    if (deep > 0) v += 12 + (deep > 10 ? 24 : deep * 2);
    else {
        const unsigned k = cw_hash((unsigned)x, (unsigned)y) & 255u;
        if (k > 246u) v = 128 + fx_sin((int32_t)(te_room.ms * 3u) + (int32_t)k * 1100 + x * 50) * 80 / 256;
    }
    return v > 215 ? 215 : v;
}
/* a spool: as much tape on it as `wound` (0 .. 256), its three spokes at `turn` */
static void te_spool(void *r, int cx, int cy, int wound, int32_t turn, const uint8_t *tape)
{
    cw_ring(r, cx, cy, 15, 15, 12, CW_Q(1), CW_GREY);
    const int R = 6 + wound * 5 / 256;
    cw_ring(r, cx, cy, R, R, 12, CW_Q(4), tape);
    for (int q = 0; q < 3; q++) {
        const int32_t a = turn + q * 2731;
        cw_lnq(r, CW_Q(cx) + fx_sin(a + 2048) * 4, CW_Q(cy) + fx_sin(a) * 4, CW_Q(cx) + fx_sin(a + 2048) * 18, CW_Q(cy) + fx_sin(a) * 18, CW_Q(1), CW_WHITE);
    }
}
/* a sine on the screen's clock that goes on by a radian every `radian` ms, from `at` thousandths of a radian: -256 .. 256 */
static int te_sway(uint32_t radian, int at) { return fx_sin(fx_turn(te_room.ms, radian) + at * 1304 / 1000); }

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

    const uint8_t *tape = tone < 13100 ? TE_DARK : tone > 19700 ? CW_BLUE : CW_GREEN, *dark = tone > 19700 ? TE_NIGHT : TE_DEEP;
    const uint32_t step = (uint32_t)(dt > 0 && dt < 200 ? dt : 16);
    const int kick = fx_fade(since, 170u), up = since < 420u;
    te_reel_q8 += step * 333824u / (60u + every * 3u / 8u);
    const int32_t turn = (int32_t)(te_reel_q8 >> 8);
    te_room.ms = ms;

    /* the sounds on their way */
    te_sound sound[FX_STARTS];
    int sounds = 0, repeat = 0;
    for (int n = 0; n < FX_STARTS; n++) {
        if (!te_ear.at[n]) continue;
        uint32_t age = ms - te_ear.at[n];
        int level = 32767, trips = 0;
        while (age >= every && level > 2000) {
            age -= every;
            if (trips++) level = (level * feedback) >> 15;
        }
        if (age >= every) continue;
        if (trips && age < 200u) {                              /* it has just gone back in, and is heard */
            const int heard = (level >> 7) * (200 - (int)age) / 200;
            if (heard > repeat) repeat = heard;
        }
        const int strong = (trips ? (level * feedback) >> 15 : level) >> 7;
        if (strong < 16) continue;
        sound[sounds].along = (int)(age * 1024u / every) * 4;
        sound[sounds++].strong = strong;
    }

    /* Clawd, thrown up a little by each sound */
    cw_pose p = { 0 };
    p.phones = 1;
    int off_ground = 0;
    if (up) {
        const cw_hop h = cw_jump((int)since / 16, 20, 10);
        off_ground = h.up;
        p.squash = h.squash;
        p.arm_l = 3;
        p.arm_r = 2;
        p.eyes = CW_EYES_HAPPY;
    } else {
        p.arm_l = (int8_t)(2 + te_sway(170, 0) / 200);
        p.arm_r = 1;
        p.eyes = (int8_t)(cw_blink(ms / 16) ? CW_EYES_SHUT : CW_EYES_OPEN);
    }
    p.lean = (int8_t)(te_sway(350, 0) * 2 / 256);
    const int cx = 182 + length * 7 + te_sway(900, 0) * 2 / 256, head = TE_FLOOR - 30 - off_ground;
    const int mx = 4 + fx_sin((int32_t)(ms * 93u)) * kick / 40000, my = 28, slot = mx + 88, out_y = my + 52, in_y = my + 12;

    /* the strand: along the floor, up behind Clawd, over to the hand */
    te_tape.count = 0;
    te_put(slot, out_y);
    te_curve(slot + 11, out_y, slot + 7, TE_FLOOR - 4, slot + 20, TE_FLOOR - 4, 4);
    const int start = te_tape.x[te_tape.count - 1];
    for (int i = 1; i <= 5; i++)
        te_put(start + (cx + 6 - start) * i / 5, TE_FLOOR - 4 - (i < 5 ? fx_size(fx_sin(i * 2450 - fx_turn(ms, 260))) * (2 + kick / 80) / 256 : 0));
    const int split = te_tape.count + 3;                        /* from here on it lies in front of Clawd */
    te_curve(cx + 28, TE_FLOOR - 4, cx + 39, TE_FLOOR - 6, cx + 30, head + 12, 4);
    const int arch = 11 + te_sway(830, 0) * 7 / 256 + kick * 7 / 256, side = 5 + te_sway(620, 1000) * 4 / 256;
    const int hand_x = cx - 27, hand_y = head + (up ? 2 : 7) + te_sway(170, 0) * 2 / 256;
    te_curve(cx + 33 + side, head - arch - 5, cx - 20 - side / 2, head - arch - 8, hand_x, hand_y, 6);

    /* the way back: a slack line with whole loops laid in it */
    const int across = hand_x - slot, room = across / 22;
    int loops = 1 + ((feedback * 2 + 16384) >> 15), from = 0;
    if (loops > room) loops = room < 1 ? 1 : room;
    if (loops > TE_LOOPS) loops = TE_LOOPS;
    const int bends = loops > 2 ? 9 : 12, bows = loops > 2 ? 2 : 3;     /* fewer points where there are more loops: the screen has a limit */
    const int all = loops * 256 + 141, gap = across * 256 / all, slack = 9 + 15 * (256 + te_sway(1150, 0)) / 512;
    for (int l = 0; l <= loops; l++) {
        const int to = l < loops ? (l * 256 + 159) * 256 / all : 256;
        int x = 0, y = 0;
        for (int i = 1; i <= bows; i++) {
            const int q = from + (to - from) * i / bows, bow = fx_sin(q * 16);
            x = hand_x - across * q / 256;
            y = hand_y + (in_y - hand_y) * q / 256 + slack * bow / 256 + fx_sin(q * 36 - fx_turn(ms, 190)) * 2 / 256 * bow / 256;
            te_put(x, y);
        }
        if (l == loops) break;
        int open = 0;                                           /* a sound that comes through */
        for (int n = 0; n < sounds; n++) {
            const int near = 56 - fx_size((sound[n].along - 2294) * 145 / 1024 - to);
            if (near > 0 && near * sound[n].strong > open) open = near * sound[n].strong;
        }
        open = open * 5 / 256;
        const int big = 190 + te_sway(470, -2100 * l) * 77 / 256 + open * 154 / 256 + kick * 51 / 256;
        const int shape = te_sway(690, 2400 * l), tilt = te_sway(880, 1700 * l) * 77 / 256;
        const int wide = fx_held(14 * big / 256 * (512 + shape) / 512, 7, gap * 159 / 256);
        const int tall = fx_held(15 * big / 256 * (569 - shape) / 512, 7, (y - TE_TOP - 5) / 2);
        for (int i = 1; i <= bends; i++) {
            const int32_t a = i * 8192 / bends;
            const int rise = (256 - fx_sin(a + 2048)) * tall / 256;
            te_put(x - fx_sin(a) * wide / 256 + rise * tilt / 256 - i * 3 / bends, y - rise);
        }
        from = to + 3 * 256 / across;
    }

    te_room.cx = cx; te_room.cy = TE_FLOOR - 20;
    te_room.glow = 150 + kick * 90 / 256;
    te_room.ring = since < 900u ? (int)(since * 43u / 256u) : -99;
    te_room.ringing = since < 900u ? (900 - (int)since) * 84 / 900 : 0;
    for (int i = 0; i < 41; i++)
        te_room.hill[i] = (uint8_t)(TE_TOP + 45 + te_sway(5200, i * 210) * 10 / 256 + fx_sin(i * 454 - fx_turn(ms, 3900)) * 6 / 256);
    fx_dots(r, 0, 320, TE_TOP, TE_SOUTH, te_row, te_dots);

    /* the machine */
    cw_box(r, mx, my - 2, 87, 1, CW_GREY); cw_box(r, mx, my + 61, 87, 1, CW_GREY);
    cw_box(r, mx, my - 2, 1, 64, CW_GREY); cw_box(r, mx + 86, my - 2, 1, 64, CW_GREY);
    te_spool(r, mx + 23, my + 24, 90, turn, tape);
    te_spool(r, mx + 64, my + 24, 230, turn, tape);
    for (int i = 0; i < 7; i++) cw_box(r, mx + 23 + i * 6, my + 47, 4, 5, i * 36 < kick ? (i > 4 ? CW_RED : FX_LIGHT) : CW_DIM);

    const int run = (int)(te_reel_q8 / 32768u % 28u);
    te_strip(r, 0, split, 0, tape);
    te_running(r, 0, split, run, dark, sound, sounds);
    cw_clawd(r, cx - 18, TE_FLOOR - 30 - off_ground, 3, &p);
    for (int a = split; a < te_tape.count - 1; a += 7) te_strip(r, a, a + 7 < te_tape.count - 1 ? a + 7 : te_tape.count - 1, 1, tape);
    te_running(r, split, te_tape.count - 1, run, dark, sound, sounds);

    /* the two heads: red as a sound goes on, white as its repeat comes off */
    cw_box(r, slot - 4, out_y - 6, 7, 12, CW_BLACK); cw_box(r, slot - 3, out_y - 5, 5, 10, since < 150u ? CW_RED : CW_GREY);
    cw_box(r, slot - 4, in_y - 6, 7, 12, CW_BLACK); cw_box(r, slot - 3, in_y - 5, 5, 10, repeat > 30 ? fx_grey(repeat < 128 ? 128 : repeat) : CW_GREY);

    char val[4][16];
    cw_put(val[0], fxc_length_name[length]);
    cw_pct(val[1], feedback);
    cw_put(val[2], tone < 13100 ? "dark" : tone > 19700 ? "thin" : "open");
    cw_pct(val[3], k[3]);
    const int16_t fill[4] = { (int16_t)(length * 32767 / (FXC_LENGTHS - 1)), k[1], k[2], k[3] };
    fx_frame_draw(r, pos, "clawd tape echo", fxc_length_name[length], lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_tapeecho = { te_screen_init, te_screen_update };
