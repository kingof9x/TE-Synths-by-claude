/* "clawd delay" for the original OP-1 (op1r plugin): clean repeats in time with the OP-1's tempo.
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

/* ---- the screen (GUI thread): Clawd stands on a pillar of rock in a canyon at night and shouts HEY whenever a sound
 * comes in. The voice crosses to the left wall in the time the delay takes, and the rock lights up around where it lands
 * as the repeat sounds; then it crosses to the right wall, and so on, dimmer by the feedback. On the master the
 * spread is how far apart the walls stand; elsewhere the effect is mono and they stand close. ---- */
static fx_ear sd_ear;

enum { SD_WALLS = 3, SD_TOP = 20, SD_FLOOR = 95, SD_SOUTH = 108 };
static struct {
    int middle, near[SD_WALLS], edge[SD_WALLS][2], grain[SD_WALLS][2], lit[2], ring[2], flash[2], moon_x, y;
} sd_canyon;

/* the walls' edges on this row, from the middle: three a side, each further back and higher than the one before */
static void sd_row(int y)
{
    const int q = y - SD_TOP;
    sd_canyon.y = y;
    for (int n = 0; n < SD_WALLS; n++)
        for (int e = 0; e < 2; e++) {
            const int wave = fx_sin(q * 59 + n * 2608 + e * 1304), step = (int)cw_hash((unsigned)(q / 9 + n * 31), (unsigned)e + 7u) - 128;
            sd_canyon.edge[n][e] = sd_canyon.near[n] + wave * (n * 7 - 5) / 256 + step * (12 - 2 * n) / 256 - (q - 30) / 6;
            sd_canyon.grain[n][e] = (int)cw_hash((unsigned)(q / 6 + n * 9), (unsigned)e) * (n < 2 ? 40 : 20) / 256;
        }
}
static int sd_dot(int x)
{
    static const int16_t base[SD_WALLS] = { 84, 58, 36 }, rim[SD_WALLS] = { 100, 66, 34 }, slope[SD_WALLS] = { 22, 25, 29 }, glow_of[SD_WALLS] = { 256, 180, 100 };
    const int e = x > sd_canyon.middle, dx = e ? x - sd_canyon.middle : sd_canyon.middle - x, y = sd_canyon.y;
    for (int n = 0; n < SD_WALLS; n++) {
        const int depth = dx - sd_canyon.edge[n][e];
        if (depth <= 0 || (n && y < SD_TOP - 14 + n * 14 + (int)cw_hash((unsigned)(x / 13 + n * 50), 2u) * 12 / 256)) continue;
        const int edge = 256 - depth * slope[n];
        int v = base[n] * fx_held(256 - depth * 3 / 2, 40, 256) / 256 + sd_canyon.grain[n][e] + (edge > 0 ? edge * rim[n] / 256 : 0);
        if (sd_canyon.lit[e]) {
            const int off = fx_size(fx_far(depth, (y - (SD_FLOOR - 20)) * 4 / 5) - sd_canyon.ring[e]);
            int glow = off < 17 ? (17 - off) * 15 * sd_canyon.lit[e] / 256 : 0;
            if (depth < 11) glow += sd_canyon.flash[e];
            v += glow * glow_of[n] / 256;
            if (v > 230 && n == 0 && sd_canyon.lit[e] > 100) return 256 | FX_TINT;
        }
        return fx_held(v, 0, 256);
    }
    const int mx = x - sd_canyon.moon_x, my = y - 38;
    if (mx * mx + my * my < 14 * 14) return 240;                                              /* the moon */
    if (y >= SD_FLOOR) return 0;
    return cw_hash((unsigned)x, (unsigned)y) > 249 ? 60 : fx_held(84 - 2 * fx_far(mx, my) + 28, 0, 50);   /* a star, or its glow */
}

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

    /* where each sound's voice is now: how many crossings it has behind it, how far it is on this one, how strong */
    struct { int trip, on, strong; uint32_t age; } voice[FX_STARTS];
    int voices = 0;
    uint32_t landed[2] = { 99999u, 99999u };
    const uint32_t ms = sd_ear.ms;
    sd_canyon.lit[0] = sd_canyon.lit[1] = 0;
    for (int q = 0; q < FX_STARTS; q++) {
        if (!sd_ear.at[q]) continue;
        uint32_t age = ms - sd_ear.at[q];
        int level = 9830 + ((22937 * k[3]) >> 15);              /* the first repeat as loud as the mix lets it */
        for (int trip = 0; trip < 24 && level > 2000; trip++) {
            if (age < every) {
                voice[voices].trip = trip;
                voice[voices].on = (int)(age * 256u / every);
                voice[voices].strong = level >> 7;
                voice[voices++].age = age;
                const int side = trip & 1 ? 0 : 1;
                if (trip && age < landed[side]) { landed[side] = age; sd_canyon.lit[side] = level >> 7; }
                break;
            }
            age -= every;
            if (trip) level = (level * feedback) >> 15;
        }
    }
    /* the canyon */
    const int spread = pos == OP1_FX_MASTER ? k[2] : 9000, half = 50 + ((spread * 74) >> 15), sway = fx_sin(fx_turn(ms, 2600));
    const int middle = 160 + sway * 4 / 256;
    sd_canyon.middle = middle;
    sd_canyon.moon_x = middle - sway * 6 / 256 + fx_held(half * 5 / 8, 0, 40);
    for (int n = 0; n < SD_WALLS; n++) sd_canyon.near[n] = half - half * n / 4;
    for (int e = 0; e < 2; e++) {
        const int age = (int)landed[e], strong = sd_canyon.lit[e];
        if (landed[e] >= 700u) { sd_canyon.lit[e] = 0; continue; }
        sd_canyon.lit[e] = strong * (700 - age) / 540;          /* 1.3 of it at first, none after 0.7 s */
        sd_canyon.ring[e] = age / 9;
        sd_canyon.flash[e] = age < 150 ? strong * (150 - age) / 200 : 0;
    }
    fx_dots(r, 0, 320, SD_TOP, SD_SOUTH, sd_row, sd_dot);
    /* mist on its floor */
    for (int m = 0; m < 2; m++)
        for (int x = 0; x < 312; x += 12) {
            const int v = fx_sin(x * 41 + fx_turn(ms, 1500u - (unsigned)m * 300u) + m * 2608) + fx_sin(x * 101 - fx_turn(ms, 2100u));
            if (v > 80) cw_box(r, x, SD_FLOOR + 5 + m * 5, v > 256 ? 8 : 4, 1, v > 300 ? CW_GREY : CW_DIM);
        }
    /* the voices: arcs of dots from wall to wall, and what comes back from the rock */
    static const uint8_t lead[6] = { 0, 1, 3, 6, 10, 15 };
    const int reach = half * 9 / 10;
    for (int n = 0; n < voices; n++) {
        const int trip = voice[n].trip, toward = trip & 1 ? 1 : -1, from = trip ? -toward * reach : 0, to = toward * reach;
        for (int j = 0; j < 2; j++) {
            const int on = voice[n].on - j * 24;
            if (on < 0) continue;
            const int x = middle + from + (to - from) * on / 256, strong = voice[n].strong * (3 - j) / 3, z = strong > 110 ? 3 : 2, step = 4 + on / 100;
            for (int h = -5; h <= 5; h++) cw_box(r, x - toward * lead[h < 0 ? -h : h], SD_FLOOR - 21 + h * step, z, z, fx_grey(strong));
        }
        if (trip && voice[n].age < 500u) {
            const int strong = voice[n].strong, z = strong > 100 ? 2 : 1, w = 17 * z, late = (int)voice[n].age;
            const int x = fx_held((trip & 1 ? middle - half : middle + half) - w / 2, 4, 314 - w), y = 60 - trip % 3 * 9 - 14 * cw_ease_out2(late * 65) / 32767;
            cw_box(r, x - 2, y - 1, w + 4, 7 * z + 2, CW_BLACK);
            cw_str(r, x, y, "hey", z, late < 80 ? CW_WHITE : fx_grey(strong - late / 8));
        }
    }
    /* the pillar, and Clawd on it */
    for (int y = SD_FLOOR, row = 0; row < 3; y += 4, row++)
        for (int x = -25, c = 0; x < 25; x += 6, c++)
            cw_box(r, middle + x + (row & 1) * 2, y, 5, 3, row == 0 ? FX_LIGHT : cw_hash((unsigned)c, (unsigned)row) > 140 ? CW_GREY : CW_DIM);
    cw_pose p = { 0 };
    const int shout = since < 260u;
    p.eyes = (int8_t)(shout || cw_blink(ms / 16) ? CW_EYES_SHUT : CW_EYES_OPEN);
    if (shout) { p.arm_l = p.arm_r = 3; p.squash = (int8_t)((260u - since) / 130u); }
    else if (landed[0] < 700u || landed[1] < 700u) p.lean = p.look = landed[0] < landed[1] ? -1 : 1;     /* it looks where the echo came from */
    cw_clawd(r, middle - 18, SD_FLOOR - 30, 3, &p);
    if (shout) {
        cw_box(r, middle - 5, SD_FLOOR - 15, 10, 8, CW_BLACK);
        cw_box(r, middle - 19, SD_FLOOR - 52 - (int)since / 40, 38, 18, CW_BLACK);
        cw_str_mid(r, middle, SD_FLOOR - 50 - (int)since / 40, "HEY", 2, CW_WHITE);
    }

    char val[4][16];
    cw_put(val[0], fxc_length_name[length]);
    cw_pct(val[1], feedback);
    if (pos == OP1_FX_MASTER) cw_pct(val[2], k[2]); else cw_put(val[2], "mono");
    cw_pct(val[3], k[3]);
    const int16_t fill[4] = { (int16_t)(length * 32767 / (FXC_LENGTHS - 1)), k[1], pos == OP1_FX_MASTER ? k[2] : 0, k[3] };
    fx_frame_draw(r, pos, "clawd delay", fxc_length_name[length], lab, (const char (*)[16])val, fill);
}

const op1_screen_t SCREEN_syncdelay = { sd_screen_init, sd_screen_update };
