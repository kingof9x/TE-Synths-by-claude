/* "clawd 909 drums" for the original OP-1 (op1r plugin): a synthesized drum kit in the 909's manner, one drum per key,
 * played from synth mode. The engine is common/drumkit.h; this file is the kit's 24 sounds and its screen. Against
 * the 808 kit: kicks with a deep fast pitch sweep and a click, snares with more noise, hats and cymbals that are
 * mostly noise, toms that sweep.
 *   blue tune   green decay   white tone   red snap
 * Keys, from the lowest (F), repeating every two octaves:
 *   F kick, F# long kick, G snare, G# rim shot, A bright snare, A# clap, B low tom, C closed hat, C# mid tom,
 *   D open hat, D# high tom, E crash, F soft kick, F# ride, G low snare, G# short rim, A snare roll hit, A# short
 *   clap, B hard kick, C pedal hat, C# floor tom, D long open hat, D# ride bell, E short crash.
 * The firmware's envelope comes after the engine: give the sound full sustain and a long release, or a short key press
 * cuts the drum off. The OP-1 Field version is op-1-field/bass-drums-and-sequencer (drums909); this is a new build for op1r, not that code.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#include "../../common/clawd.h"
enum { P_KICK, P_SNARE, P_HAT, P_TOM, P_RIDE, P_CRASH, P_N };
#define DK_SOUNDS d9_sounds
#define HAT 1
#include "../../common/drumkit.h"
/*    kind      choke           piece     f1    f2    decay pdepth ptime noise  ndecay level  name */
static const dk_sound d9_sounds[DK_KEYS] = {
    { DK_TONE,  0,              P_KICK,   52,   0,    150,  900,   9,    14000, 3,     32767, "kick" },
    { DK_TONE,  0,              P_KICK,   48,   0,    420,  800,   10,   12000, 3,     32767, "long kick" },
    { DK_TONE,  0,              P_SNARE,  185,  330,  50,   200,   8,    30000, 110,   26000, "snare" },
    { DK_TONE,  0,              P_SNARE,  500,  1050, 7,    100,   3,    10000, 5,     26000, "rim shot" },
    { DK_TONE,  0,              P_SNARE,  220,  390,  40,   200,   7,    32000, 80,    26000, "bright snare" },
    { DK_CLAP,  0,              P_SNARE,  0,    0,    130,  0,     0,    0,     0,     30000, "clap" },
    { DK_TONE,  0,              P_TOM,    85,   0,    200,  400,   30,   5000,  20,    30000, "low tom" },
    { DK_METAL, HAT,            P_HAT,    6000, 0,    26,   0,     0,    26000, 0,     20000, "closed hat" },
    { DK_TONE,  0,              P_TOM,    125,  0,    170,  400,   26,   5000,  20,    30000, "mid tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    6000, 0,    300,  0,     0,    26000, 0,     20000, "open hat" },
    { DK_TONE,  0,              P_TOM,    180,  0,    140,  400,   22,   5000,  20,    30000, "high tom" },
    { DK_METAL, 0,              P_CRASH,  3500, 0,    1100, 0,     0,    30000, 0,     18000, "crash" },
    { DK_TONE,  0,              P_KICK,   50,   0,    200,  400,   14,   3000,  3,     32767, "soft kick" },
    { DK_METAL, 0,              P_RIDE,   5000, 0,    700,  0,     0,    12000, 0,     16000, "ride" },
    { DK_TONE,  0,              P_SNARE,  160,  290,  60,   200,   9,    28000, 130,   26000, "low snare" },
    { DK_TONE,  0,              P_SNARE,  700,  1500, 4,    0,     0,    6000,  3,     24000, "short rim" },
    { DK_TONE,  0,              P_SNARE,  200,  350,  30,   150,   6,    24000, 45,    22000, "ghost snare" },
    { DK_CLAP,  0,              P_SNARE,  0,    0,    45,   0,     0,    0,     0,     30000, "short clap" },
    { DK_TONE,  0,              P_KICK,   58,   0,    100,  1200,  6,    20000, 4,     32767, "hard kick" },
    { DK_METAL, HAT,            P_HAT,    6000, 0,    50,   0,     0,    26000, 0,     18000, "pedal hat" },
    { DK_TONE,  0,              P_TOM,    68,   0,    260,  400,   34,   5000,  20,    30000, "floor tom" },
    { DK_METAL, HAT | DK_OPEN,  P_HAT,    6000, 0,    600,  0,     0,    26000, 0,     20000, "long open hat" },
    { DK_BELL,  0,              P_RIDE,   587,  845,  260,  0,     0,    0,     0,     22000, "ride bell" },
    { DK_METAL, 0,              P_CRASH,  4500, 0,    450,  0,     0,    30000, 0,     18000, "short crash" },
};

const op1_engine_t ENGINE_drums909 = { dk_note_on, dk_render, 0, { OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE, OP1_PRESS_NONE } };

/* ======================= screen (GUI thread) =======================
 * Clawd, in shades and headphones, plays the box to a warehouse. Kicks make the crowd jump, snares and claps flash the
 * hatched wall, hats fire the lasers (tone fans them out), cymbals light the lamps, toms light the box's pads. The
 * name of the last drum is top right. */
static uint32_t d9_t, d9_seen, d9_beat;

static void d9_screen_init(void *scr) { (void)scr; }

static void d9_screen_update(void *scr, int dt)
{
    static const char *const lab[4] = { "tune", "decay", "tone", "snap" };
    int slot = OP1_SCREEN_SLOT & 7;
    int16_t k[4];
    op1_synth_knobs_live(slot, k);
    for (int i = 0; i < 4; i++) k[i] = (int16_t)cw_k(k[i]);
    d9_t++;
    uint32_t hits = dk_hits;
    int key = dk_last < DK_KEYS ? dk_last : 0;
    if (hits != d9_seen) { d9_seen = hits; if (d9_sounds[key].piece == P_KICK) d9_beat++; }
    int lit[P_N] = { 0 };
    for (int i = 0; i < DK_KEYS; i++) { int p = d9_sounds[i].piece; if (dk_level[i] > lit[p]) lit[p] = dk_level[i]; }
    op1_screen_draw(scr, dt);
    void *r = op1_raster();
    const int cx = 160;
    /* the warehouse wall: dots, turning to hatching on a snare or clap (snap: how much of it) */
    int flash = lit[P_SNARE] > 12000;
    for (int row = 0; row < 10; row++)
        for (int c = 0; c < 53; c++) {
            int d = (c > 26 ? c - 26 : 26 - c) + row * 2;
            if (d <= 11 || ((c + row) & 1)) continue;
            int x = 2 + c * 6, y = 21 + row * 6;
            if (flash && (int)cw_hash((unsigned)c, (unsigned)row) < 90 + (k[3] >> 8)) cw_ln(r, x + 4, y, x, y + 6, 1, CW_GREY);
            else cw_box(r, x + 2, y + 4, 1, 1, CW_DIM);
        }
    /* lasers from the two lamps: the hats fire them, tone fans them out */
    if (lit[P_HAT] > 4000)
        for (int i = 0; i < 6; i++) {
            static const uint8_t *const cols[3] = { CW_RED, CW_GREEN, CW_BLUE };
            int sd = i & 1 ? 1 : -1, x0 = cx + sd * 67;
            int32_t a = (i >> 1) * 313 - 65 + (k[2] * 456 >> 15) + (op1_sin((int32_t)(d9_t * 34u + (unsigned)i * 1638u) & 8191) * 208 >> 15);
            int x1 = x0 + sd * 20 - sd * (int)(173 * op1_sin(a & 8191) >> 15), y1 = 20 + (int)(73 * op1_sin((a + 2048) & 8191) >> 15);
            if (x1 < 4) x1 = 4;
            if (x1 > 316) x1 = 316;
            if (y1 > 88) y1 = 88;
            if (y1 < 25) y1 = 25;
            cw_lnq(r, CW_Q(x0), CW_Q(23), CW_Q(x1), CW_Q(y1), lit[P_HAT] > 20000 ? 0x800 : 0x400, cols[(i >> 1) % 3]);
        }
    cw_box(r, cx - 73, 20, 12, 4, lit[P_CRASH] > 5000 ? CW_WHITE : CW_GREY);          /* the lamps: the cymbals light them */
    cw_box(r, cx + 61, 20, 12, 4, lit[P_RIDE] > 5000 ? CW_WHITE : CW_GREY);
    /* Clawd, nodding with the kick, an arm up on every other one */
    int nod = lit[P_KICK] > 16000 ? 3 : lit[P_KICK] > 6000 ? 1 : 0;
    cw_pose p = { 0 };
    p.no_legs = 1; p.phones = 1; p.eyes = CW_EYES_SHADES;
    p.arm_r = (int8_t)(d9_beat & 1 ? 2 : 0); p.arm_l = (int8_t)(d9_beat & 1 ? 0 : 2);
    p.squash = (int8_t)(nod > 1 ? 2 : 0);
    cw_clawd(r, cx - 24 + (nod ? (d9_beat & 1 ? 1 : -1) : 0), 34 + nod, 4, &p);
    /* the table: two decks and the box. Its lamp is the kick, its steps the toms */
    cw_box(r, 78, 67, 164, 20, CW_BLACK); cw_box(r, 80, 69, 160, 17, CW_FAINT); cw_box(r, 80, 68, 160, 1, CW_GREY);
    for (int sd = -1; sd <= 1; sd += 2) {
        int x = cx + sd * 56;
        int32_t a = (int32_t)(d9_t * 260u) & 8191;
        cw_ring(r, x, 77, 16, 6, 16, 0x400, CW_GREY); cw_ring(r, x, 77, 9, 3, 10, 0x400, CW_DIM);
        cw_box(r, x - 1, 76, 3, 3, CW_RED);
        cw_box(r, x + (int)(12 * op1_sin((a + 2048) & 8191) >> 15), 77 + (int)(4 * op1_sin(a) >> 15), 2, 1, CW_WHITE);
    }
    cw_box(r, 131, 70, 58, 15, CW_WHITE);
    cw_box(r, 133, 72, 15, 5, lit[P_KICK] > 9000 ? CW_RED : CW_BLACK);
    cw_str(r, 151, 71, "909", 1, CW_BLACK);
    cw_box(r, 172, 72, 15, 5, CW_GREEN);
    for (int i = 0; i < 16; i++)
        cw_box(r, 133 + i * 7 / 2, 80, 2, 3, i == (int)(hits & 15) ? CW_RED : lit[P_TOM] > 9000 && (i & 3) == 0 ? CW_RED : CW_GREY);
    /* the crowd: two rows, jumping with the kick */
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < (row ? 20 : 19); i++) {
            int x = (row ? 5 : 13) + i * 16, up = (lit[P_KICK] * (3 + (int)(cw_hash((unsigned)i, (unsigned)row) & 3))) >> 15;
            int y = (row ? 96 : 90) - up;
            const uint8_t *c = row ? CW_GREY : CW_DIM;
            cw_box(r, x + 3, y, 4, 4, c); cw_box(r, x + 1, y + 5, 8, 106 - y - 5, c);
            if (up > 2 && (cw_hash((unsigned)i, d9_beat + (unsigned)row) & 1)) {
                cw_ln(r, x + 1, y + 6, x - 1, y - 1, 1, c); cw_ln(r, x + 9, y + 6, x + 11, y - 1, 1, c);
            }
        }

    char val[4][16];
    dk_values(k, val);
    cw_frame_draw(r, "clawd 909 drums", hits ? d9_sounds[key].name : "play a key", lab, (const char (*)[16])val, k);
}

const op1_screen_t SCREEN_drums909 = { d9_screen_init, d9_screen_update };
