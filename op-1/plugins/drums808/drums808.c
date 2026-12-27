/* "clawd 808 drums" for the original OP-1 (op1r plugin): a synthesized drum kit in the 808's manner, one drum per key,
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
enum { P_KICK, P_SNARE, P_RIM, P_CLAP, P_HAT, P_LTOM, P_MTOM, P_HTOM, P_LCONGA, P_MCONGA, P_HCONGA, P_BELL, P_CLAVES,
       P_MARACAS, P_CYMBAL, P_N };
#define DK_SOUNDS d8_sounds
#define HAT 1
#include "../../common/drumkit.h"
/*    kind      choke           piece     f1    f2    decay pdepth ptime noise  ndecay level  name */
static const dk_sound d8_sounds[DK_KEYS] = {
    { DK_TONE,  0,              P_KICK,   48,   0,    220,  384,   12,   6000,  3,     32767, "kick" },
    { DK_TONE,  0,              P_KICK,   44,   0,    600,  300,   14,   4000,  3,     32767, "long kick" },
    { DK_TONE,  0,              P_SNARE,  180,  330,  70,   60,    10,   22000, 90,    26000, "snare" },
    { DK_TONE,  0,              P_RIM,    455,  1667, 8,    0,     0,    8000,  4,     26000, "rim shot" },
    { DK_TONE,  0,              P_SNARE,  210,  370,  45,   60,    8,    26000, 55,    26000, "tight snare" },
    { DK_CLAP,  0,              P_CLAP,   0,    0,    90,   0,     0,    0,     0,     30000, "clap" },
    { DK_TONE,  0,              P_LTOM,   90,   0,    180,  100,   40,   3000,  30,    30000, "low tom" },
    { DK_METAL, HAT,            P_HAT,    3000, 0,    22,   0,     0,    6000,  0,     20000, "closed hat" },
    { DK_TONE,  0,              P_MTOM,   130,  0,    150,  100,   35,   3000,  30,    30000, "mid tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    3000, 0,    260,  0,     0,    6000,  0,     20000, "open hat" },
    { DK_TONE,  0,              P_HTOM,   185,  0,    120,  100,   30,   3000,  30,    30000, "high tom" },
    { DK_METAL, 0,              P_CYMBAL, 1500, 0,    900,  0,     0,    5000,  0,     18000, "cymbal" },
    { DK_TONE,  0,              P_LCONGA, 175,  0,    110,  30,    20,   0,     0,     28000, "low conga" },
    { DK_BELL,  0,              P_BELL,   540,  800,  120,  0,     0,    0,     0,     26000, "cowbell" },
    { DK_TONE,  0,              P_MCONGA, 260,  0,    90,   30,    20,   0,     0,     28000, "mid conga" },
    { DK_TONE,  0,              P_CLAVES, 2500, 0,    12,   0,     0,    0,     0,     24000, "claves" },
    { DK_TONE,  0,              P_HCONGA, 390,  0,    70,   30,    20,   0,     0,     28000, "high conga" },
    { DK_TONE,  0,              P_MARACAS, 0,    0,    1,    0,     0,    20000, 14,    30000, "maracas" },
    { DK_TONE,  0,              P_KICK,   55,   0,    120,  600,   8,    12000, 4,     32767, "hard kick" },
    { DK_METAL, HAT,            P_HAT,    3000, 0,    45,   0,     0,    6000,  0,     18000, "pedal hat" },
    { DK_TONE,  0,              P_LTOM,   70,   0,    240,  100,   45,   3000,  30,    30000, "floor tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    3000, 0,    500,  0,     0,    6000,  0,     20000, "long open hat" },
    { DK_CLAP,  0,              P_CLAP,   0,    0,    40,   0,     0,    0,     0,     30000, "short clap" },
    { DK_METAL, 0,              P_CYMBAL, 3000, 0,    400,  0,     0,    8000,  0,     18000, "short cymbal" },
};

const op1_engine_t ENGINE_drums808 = { dk_note_on, dk_render, 0, { OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * Clawd at the whole kit, a piece for every drum: claves, maracas, hat, cowbell and snare to the left, toms, congas and
 * cymbal to the right, the kick in the middle. Clawd dashes to the piece that was played and its stick lands on that one,
 * which lights up; for a clap it knocks its sticks together. The row of 24 marks is the keyboard: the key of the last
 * drum is lit, and its name is top right. */
static uint32_t d8_t, d8_seen, d8_hit_at;
static uint8_t d8_piece;
static int16_t d8_go;             /* how far Clawd stands from the middle, px */

static void d8_drum(void *r, int x, int y, int w, int h, const uint8_t *c)
{
    cw_box(r, x - 1, y - 1, w + 2, h + 2, CW_BLACK);
    cw_box(r, x, y, w, 3, c); cw_box(r, x, y + h - 2, w, 2, c);
    cw_box(r, x, y + 3, w, h - 5, CW_FAINT);
    for (int i = 4; i < w - 2; i += 7) cw_box(r, x + i, y + 5, 1, h - 9, c);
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
    volatile int lit[P_N];                                          /* volatile: cleared here, not by a memset a plugin cannot call */
    for (int i = 0; i < P_N; i++) lit[i] = 0;
    for (int i = 0; i < DK_KEYS; i++) { int p = d8_sounds[i].piece; if (dk_level[i] > lit[p]) lit[p] = dk_level[i]; }
    op1_screen_draw(scr, dt);
    void *r = op1_raster();
#define LIT(p, c) (lit[p] > 9000 ? (c) : CW_GREY)
    const int cx = 160;
    static const int16_t at[P_N][2] = { { 160, 80 }, { 110, 70 }, { 125, 69 }, { 160, 24 }, { 77, 43 }, { 211, 70 }, { 229, 56 }, { 204, 53 },
                                        { 255, 66 }, { 276, 64 }, { 297, 63 }, { 104, 49 }, { 25, 73 }, { 51, 68 }, { 268, 36 } };
    const int tx = at[d8_piece][0], ty = at[d8_piece][1], mid = d8_piece == P_KICK || d8_piece == P_CLAP;
    int left = hit && !mid && tx < cx, right = hit && !mid && tx > cx, clap = hit && d8_piece == P_CLAP;
    {   /* it dashes there in three pictures and strolls back once the drum has been quiet for a while */
        int away = !hits || d8_t - d8_hit_at > 30;
        int to = away || mid ? 0 : tx < 104 ? tx - 104 : tx > 216 ? tx - 216 : 0, by = away ? 2 : 32;
        d8_go = (int16_t)(d8_go < to ? (d8_go + by < to ? d8_go + by : to) : d8_go - by > to ? d8_go - by : to);
    }
    cw_halftone(r, 4, 22, 320, 96, 7, d8_dots);
    /* what flies off the piece that was hit: letters, more with snap */
    if (hits && d8_t - d8_hit_at < 22) {
        int age = (int)(d8_t - d8_hit_at), n = 5 + (cw_k(k[3]) * 9 >> 15);
        for (int i = 0; i < n; i++) {
            int32_t a = (int32_t)cw_hash((unsigned)i, hits) * 32, R = 16 + age * (2 + (int)(cw_hash((unsigned)i, 7) & 3));
            int x = tx + (int)(R * op1_sin((a + 2048) & 8191) >> 15), y = ty + (int)(R * op1_sin(a & 8191) >> 16);
            if (x > 4 && x < 310 && y > 22 && y < 90) cw_str(r, x, y, age < 8 ? "*" : age < 15 ? "+" : ".", 1, age < 11 ? CW_WHITE : CW_GREY);
        }
    }
    /* stands */
    cw_box(r, 77, 49, 1, 44, CW_DIM); cw_ln(r, 77, 88, 70, 94, 1, CW_DIM); cw_ln(r, 77, 88, 84, 94, 1, CW_DIM);
    cw_box(r, 103, 60, 2, 12, CW_DIM); cw_box(r, 267, 38, 1, 30, CW_DIM);
    /* Clawd behind the kit, and the sticks that are not striking */
    cw_pose p = { 0 };
    p.no_legs = 1;
    p.arm_l = (int8_t)(left ? -1 : clap ? 2 : 1); p.arm_r = (int8_t)(right ? -1 : clap ? 2 : 1);
    p.look = (int8_t)(left ? -1 : right ? 1 : 0);
    p.eyes = (int8_t)(hit && mid ? CW_EYES_HAPPY : cw_blink(d8_t) ? CW_EYES_SHUT : CW_EYES_OPEN);
    const int age = hits ? (int)(d8_t - d8_hit_at) : 99;                /* the hit pose is held, then eases back */
    int by = 30 + (age < 5 ? 2 : age < 10 ? 1 : 0), bx = cx + d8_go;
    p.squash = (int8_t)(age < 5 && d8_piece == P_KICK ? 2 : 0);
    cw_clawd(r, bx - 24, by, 4, &p);
    if (clap) { cw_ln(r, bx - 31, by + 10, tx + 3, ty, 2, CW_WHITE); cw_ln(r, bx + 31, by + 10, tx - 3, ty, 2, CW_WHITE); }
    else {
        if (!left) cw_ln(r, bx - 31, by + 14, bx - 43, by + 1, 2, CW_WHITE);
        if (!right) cw_ln(r, bx + 31, by + 14, bx + 43, by - 1, 2, CW_WHITE);
    }
    /* hat: the top plate lifts when an open hat rings */
    int open = lit[P_HAT] > 9000 && (d8_sounds[key].choke & DK_OPEN) ? 2 : 0;
    cw_box(r, 63, 45 - open, 29, 2, LIT(P_HAT, CW_BLUE)); cw_box(r, 63, 48, 29, 2, LIT(P_HAT, CW_BLUE));
    cw_box(r, 75, 41 - open, 5, 4, LIT(P_HAT, CW_BLUE));
    /* cymbal: it swings while it rings */
    int sw = lit[P_CYMBAL] > 4000 ? (int)(op1_sin((int32_t)(d8_t * 500u) & 8191) * 3 >> 15) : 0;
    cw_ln(r, 248, 38 + sw, 288, 38 - sw, 3, LIT(P_CYMBAL, CW_GREEN));
    cw_box(r, 264, 34, 7, 3, LIT(P_CYMBAL, CW_GREEN));
    /* cowbell on its arm */
    cw_box(r, 99, 50, 10, 3, LIT(P_BELL, CW_WHITE)); cw_box(r, 97, 53, 14, 4, LIT(P_BELL, CW_WHITE));
    cw_box(r, 95, 57, 18, 4, LIT(P_BELL, CW_WHITE)); cw_box(r, 95, 61, 18, 1, CW_DIM);
    /* claves and maracas on their table */
    {
        int tap = lit[P_CLAVES] > 9000 ? 0 : 2, sh = lit[P_MARACAS] > 9000 ? (d8_t & 2 ? 1 : -1) : 0;
        cw_ln(r, 16, 72 - tap, 35, 77 - tap, 3, LIT(P_CLAVES, CW_BLUE)); cw_ln(r, 16, 78, 35, 74, 3, LIT(P_CLAVES, CW_BLUE));
        for (int i = 0; i < 2; i++) {
            int x = 44 + i * 10 + (i ? -sh : sh);
            cw_box(r, x, 66, 7, 8, LIT(P_MARACAS, CW_BLUE)); cw_box(r, x + 1, 64, 5, 12, LIT(P_MARACAS, CW_BLUE)); cw_box(r, x + 3, 76, 1, 4, LIT(P_MARACAS, CW_BLUE));
        }
        cw_box(r, 12, 80, 51, 2, CW_DIM); cw_box(r, 16, 82, 1, 12, CW_DIM); cw_box(r, 58, 82, 1, 12, CW_DIM);
    }
    /* two toms over the floor tom, the snare with its rim, three congas, the kick */
    d8_drum(r, 193, 53, 21, 13, LIT(P_HTOM, CW_WHITE));
    d8_drum(r, 217, 56, 24, 13, LIT(P_MTOM, CW_WHITE));
    d8_drum(r, 192, 71, 39, 22, LIT(P_LTOM, CW_WHITE));
    d8_drum(r, 91, 71, 39, 20, LIT(P_SNARE, CW_RED));
    if (lit[P_RIM] > 9000) { cw_box(r, 89, 69, 42, 2, CW_WHITE); cw_box(r, 127, 69, 4, 7, CW_WHITE); }
    for (int i = 0; i < 3; i++) {
        int x = 246 + i * 21, y = 67 - i;
        const uint8_t *c = LIT(P_LCONGA + i, CW_GREEN);
        cw_box(r, x - 1, y - 1, 21, 95 - y, CW_BLACK);
        cw_box(r, x, y, 19, 3, c); cw_box(r, x + 1, y + 3, 17, 11, CW_FAINT); cw_box(r, x + 2, y + 14, 15, 78 - y, CW_FAINT);
        cw_box(r, x + 1, y + 10, 17, 1, c); cw_box(r, x + 3, 92, 13, 1, c);
    }
    int kr = 18 + (lit[P_KICK] > 16000 ? 1 : 0);
    for (int i = -3; i <= 3; i++) {                                      /* the kick's skin */
        static const uint8_t wd[7] = { 9, 14, 16, 17, 16, 14, 9 };
        cw_box(r, cx - wd[i + 3], 74 + i * 5 - 2, wd[i + 3] * 2, 5, CW_FAINT);
    }
    cw_ring(r, cx, 74, kr, kr, 20, 0xC00, LIT(P_KICK, CW_RED));
    cw_str_mid(r, cx + 1, 71, "808", 1, lit[P_KICK] > 9000 ? CW_WHITE : CW_GREY);
    if (left) cw_ln(r, bx - 31, by + 14, tx, ty, 2, CW_WHITE);           /* the striking stick, over the kit */
    if (right) cw_ln(r, bx + 31, by + 14, tx, ty, 2, CW_WHITE);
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
