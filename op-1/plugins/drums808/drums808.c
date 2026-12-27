/* "808 drums" for the original OP-1 (op1r plugin): a synthesized drum kit in the 808's manner, one drum per key,
 * played from synth mode. The engine is common/drumkit.h; this file is the kit's 24 sounds and its screen.
 *   blue tune   green decay   white tone   red snap
 * Keys, from the lowest (F), repeating every two octaves:
 *   F kick, F# long kick, G snare, G# rim shot, A tight snare, A# clap, B low tom, C closed hat, C# mid tom,
 *   D open hat, D# high tom, E cymbal, F low conga, F# cowbell, G mid conga, G# claves, A high conga, A# maracas,
 *   B hard kick, C pedal hat, C# floor tom, D long open hat, D# short clap, E short cymbal.
 * The firmware's envelope comes after the engine: give the sound full sustain and a long release, or a short key press
 * cuts the drum off. The OP-1 Field version is op-1-field/bass-drums-and-sequencer (drums808); this is a new build for op1r, not that code.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"
enum { P_KICK, P_SNARE, P_HAT, P_TOM, P_BELL, P_CYMBAL, P_N };
#define DK_SOUNDS d8_sounds
#define HAT 1
#include "../../common/drumkit.h"
/*    kind      choke           piece     f1    f2    decay pdepth ptime noise  ndecay level  name */
static const dk_sound d8_sounds[DK_KEYS] = {
    { DK_TONE,  0,              P_KICK,   48,   0,    220,  384,   12,   6000,  3,     32767, "kick" },
    { DK_TONE,  0,              P_KICK,   44,   0,    600,  300,   14,   4000,  3,     32767, "long kick" },
    { DK_TONE,  0,              P_SNARE,  180,  330,  70,   60,    10,   22000, 90,    26000, "snare" },
    { DK_TONE,  0,              P_SNARE,  455,  1667, 8,    0,     0,    8000,  4,     26000, "rim shot" },
    { DK_TONE,  0,              P_SNARE,  210,  370,  45,   60,    8,    26000, 55,    26000, "tight snare" },
    { DK_CLAP,  0,              P_SNARE,  0,    0,    90,   0,     0,    0,     0,     30000, "clap" },
    { DK_TONE,  0,              P_TOM,    90,   0,    180,  100,   40,   3000,  30,    30000, "low tom" },
    { DK_METAL, HAT,            P_HAT,    3000, 0,    22,   0,     0,    6000,  0,     20000, "closed hat" },
    { DK_TONE,  0,              P_TOM,    130,  0,    150,  100,   35,   3000,  30,    30000, "mid tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    3000, 0,    260,  0,     0,    6000,  0,     20000, "open hat" },
    { DK_TONE,  0,              P_TOM,    185,  0,    120,  100,   30,   3000,  30,    30000, "high tom" },
    { DK_METAL, 0,              P_CYMBAL, 1500, 0,    900,  0,     0,    5000,  0,     18000, "cymbal" },
    { DK_TONE,  0,              P_TOM,    175,  0,    110,  30,    20,   0,     0,     28000, "low conga" },
    { DK_BELL,  0,              P_BELL,   540,  800,  120,  0,     0,    0,     0,     26000, "cowbell" },
    { DK_TONE,  0,              P_TOM,    260,  0,    90,   30,    20,   0,     0,     28000, "mid conga" },
    { DK_TONE,  0,              P_BELL,   2500, 0,    12,   0,     0,    0,     0,     24000, "claves" },
    { DK_TONE,  0,              P_TOM,    390,  0,    70,   30,    20,   0,     0,     28000, "high conga" },
    { DK_TONE,  0,              P_BELL,   0,    0,    1,    0,     0,    20000, 14,    30000, "maracas" },
    { DK_TONE,  0,              P_KICK,   55,   0,    120,  600,   8,    12000, 4,     32767, "hard kick" },
    { DK_METAL, HAT,            P_HAT,    3000, 0,    45,   0,     0,    6000,  0,     18000, "pedal hat" },
    { DK_TONE,  0,              P_TOM,    70,   0,    240,  100,   45,   3000,  30,    30000, "floor tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    3000, 0,    500,  0,     0,    6000,  0,     20000, "long open hat" },
    { DK_CLAP,  0,              P_SNARE,  0,    0,    40,   0,     0,    0,     0,     30000, "short clap" },
    { DK_METAL, 0,              P_CYMBAL, 3000, 0,    400,  0,     0,    8000,  0,     18000, "short cymbal" },
};

const op1_engine_t ENGINE_drums808 = { dk_note_on, dk_render, 0, { OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * Clawd at the kit: kick in the middle, snare and hat to the left, tom, cowbell and cymbal to the right. The piece
 * that was hit lights up in a knob colour and a stick comes down on it. The row of 24 marks is the keyboard: the key
 * of the last drum is lit, and its name is top right. */
static uint32_t d8_t, d8_seen, d8_hit_at;
static uint8_t d8_piece;

static void d8_drum(void *r, int x, int y, int w, int h, const uint8_t *c)
{
    cw_box(r, x, y, w, 3, c); cw_box(r, x, y + h - 3, w, 3, c);
    cw_box(r, x, y + 3, w, h - 6, CW_FAINT);
    for (int i = 4; i < w - 3; i += 7) cw_box(r, x + i, y + 6, 1, h - 12, c);
}
static int d8_dots(int x, int y)
{
    int d = x > 160 ? x - 160 : 160 - x;
    if (d < 20 + (y - 18) / 2) return y > 84 ? 1 : 0;
    if (d < 82 + (93 - y) / 4) return 0;
    return 1 + (op1_sin((x * 282) & 8191) > 0) + (op1_sin((x * 282) & 8191) > 22000);
}

static void d8_screen_init(void *scr) { (void)scr; }

static void d8_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "tune", "decay", "tone", "snap" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4];
    op1_synth_knobs_live(slot, k);
    d8_t++;
    uint32_t hits = dk_hits;
    int key = dk_last < DK_KEYS ? dk_last : 0;
    if (hits != d8_seen) { d8_seen = hits; d8_hit_at = d8_t; d8_piece = d8_sounds[key].piece; }
    int hit = hits && d8_t - d8_hit_at < 10;
    int lit[P_N] = { 0 };
    for (int i = 0; i < DK_KEYS; i++) { int p = d8_sounds[i].piece; if (dk_level[i] > lit[p]) lit[p] = dk_level[i]; }
    op1_screen_draw(scr, dt);
    void *r = op1_raster();
#define LIT(p, c) (lit[p] > 9000 ? (c) : CW_GREY)
    const int cx = 160;
    int left = hit && (d8_piece == P_SNARE || d8_piece == P_HAT), right = hit && (d8_piece >= P_TOM);
    static const int16_t at[P_N][2] = { { 160, 74 }, { 106, 66 }, { 81, 42 }, { 216, 66 }, { 204, 46 }, { 245, 38 } };
    cw_halftone(r, 4, 22, 320, 96, 7, d8_dots);
    /* what flies off the piece that was hit: letters, more with snap */
    if (hits && d8_t - d8_hit_at < 22) {
        int age = (int)(d8_t - d8_hit_at), n = 5 + (cw_k(k[3]) * 9 >> 15);
        for (int i = 0; i < n; i++) {
            int32_t a = (int32_t)cw_hash((unsigned)i, hits) * 32, R = 16 + age * (2 + (int)(cw_hash((unsigned)i, 7) & 3));
            int x = at[d8_piece][0] + (int)(R * op1_sin((a + 2048) & 8191) >> 15), y = at[d8_piece][1] + (int)(R * op1_sin(a & 8191) >> 16);
            if (x > 4 && x < 310 && y > 22 && y < 90) cw_str(r, x, y, age < 8 ? "*" : age < 15 ? "+" : ".", 1, age < 11 ? CW_WHITE : CW_GREY);
        }
    }
    /* stands */
    cw_box(r, 81, 49, 1, 44, CW_DIM); cw_ln(r, 81, 88, 73, 94, 1, CW_DIM); cw_ln(r, 81, 88, 89, 94, 1, CW_DIM);
    cw_box(r, 244, 43, 1, 50, CW_DIM); cw_ln(r, 244, 88, 236, 94, 1, CW_DIM); cw_ln(r, 244, 88, 252, 94, 1, CW_DIM);
    /* Clawd behind the kit, and the sticks */
    cw_pose p = { 0 };
    p.no_legs = 1;
    p.arm_l = (int8_t)(left ? -1 : 1); p.arm_r = (int8_t)(right ? -1 : 1);
    p.look = (int8_t)(left ? -1 : right ? 1 : 0);
    p.eyes = (int8_t)(hit && d8_piece == P_KICK ? CW_EYES_HAPPY : cw_blink(d8_t) ? CW_EYES_SHUT : CW_EYES_OPEN);
    const int age = hits ? (int)(d8_t - d8_hit_at) : 99;                /* the hit pose is held, then eases back */
    int by = 30 + (age < 5 ? 2 : age < 10 ? 1 : 0);
    p.squash = (int8_t)(age < 5 && d8_piece == P_KICK ? 2 : 0);
    cw_clawd(r, cx - 24, by, 4, &p);
    static const int16_t tip[P_N][2] = { { 0, 0 }, { 109, 67 }, { 95, 43 }, { 211, 67 }, { 204, 48 }, { 233, 39 } };
    cw_ln(r, cx - 31, by + 14, left ? tip[d8_piece][0] : cx - 43, left ? tip[d8_piece][1] : by + 1, 2, CW_WHITE);
    cw_ln(r, cx + 31, by + 14, right ? tip[d8_piece][0] : cx + 43, right ? tip[d8_piece][1] : by - 1, 2, CW_WHITE);
    /* hat: the top plate lifts when an open hat rings */
    int open = lit[P_HAT] > 9000 && (d8_sounds[key].choke & DK_OPEN) ? 2 : 0;
    cw_box(r, 67, 45 - open, 29, 2, LIT(P_HAT, CW_BLUE)); cw_box(r, 67, 48, 29, 2, LIT(P_HAT, CW_BLUE));
    cw_box(r, 79, 41 - open, 5, 4, LIT(P_HAT, CW_BLUE));
    /* cymbal: it swings while it rings */
    int sw = lit[P_CYMBAL] > 4000 ? (int)(op1_sin((int32_t)(d8_t * 500u) & 8191) * 3 >> 15) : 0;
    cw_ln(r, 227, 41 + sw, 263, 41 - sw, 3, LIT(P_CYMBAL, CW_GREEN));
    cw_box(r, 241, 37, 7, 3, LIT(P_CYMBAL, CW_GREEN));
    /* cowbell on its arm */
    {
        static const uint8_t bell[5][2] = { { 6, 12 }, { 3, 18 }, { 3, 18 }, { 0, 24 }, { 0, 24 } };
        for (int i = 0; i < 5; i++) cw_box(r, 193 + bell[i][0], 50 + i * 3, bell[i][1], 3, lit[P_BELL] > 9000 ? CW_WHITE : CW_GREY);
        cw_box(r, 193, 65, 22, 2, CW_DIM); cw_box(r, 203, 67, 2, 6, CW_DIM);
    }
    /* snare, tom, kick */
    d8_drum(r, 87, 71, 39, 20, LIT(P_SNARE, CW_RED));
    d8_drum(r, 197, 71, 39, 20, LIT(P_TOM, CW_WHITE));
    int kr = 18 + (lit[P_KICK] > 16000 ? 1 : 0);
    for (int i = -3; i <= 3; i++) {                                      /* the kick's skin */
        static const uint8_t wd[7] = { 9, 14, 16, 17, 16, 14, 9 };
        cw_box(r, cx - wd[i + 3], 74 + i * 5 - 2, wd[i + 3] * 2, 5, CW_FAINT);
    }
    cw_ring(r, cx, 74, kr, kr, 20, 0xC00, LIT(P_KICK, CW_RED));
    cw_str_mid(r, cx + 1, 71, "808", 1, lit[P_KICK] > 9000 ? CW_WHITE : CW_GREY);
    /* the 24 keys, in the box's own run of colours; a mark over the last one played */
    for (int i = 0; i < DK_KEYS; i++) {
        static const uint8_t *const kc[4] = { CW_RED, CW_GREEN, CW_GREY, CW_WHITE };
        int on = hits && i == key && lit[d8_sounds[i].piece] > 2000;
        cw_box(r, 28 + i * 11, 99, 9, 5, on || dk_level[i] > 2000 ? kc[i / 6] : CW_FAINT);
        cw_box(r, 28 + i * 11, 104, 9, 1, kc[i / 6]);
        if (hits && i == key) cw_box(r, 28 + i * 11, 96, 9, 1, CW_CLAWD);
    }

    char val[4][16];
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    dk_values(k, val);
    cw_frame_draw(r, "clawd 808 drums", hits ? d8_sounds[key].name : "play a key", lab, (const char (*)[16])val, k);
}

const op1_screen_t SCREEN_drums808 = { d8_screen_init, d8_screen_update };
