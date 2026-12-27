/* Host checks of the three effects' sends (common/fx.h), included by each effect's test after harness/plugin_test.h.
 * Copyright (C) 2026 Callum (kingof9x) and Claude. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE
 * and NOTICE). */
#ifndef FX_TEST_H
#define FX_TEST_H
extern int16_t fx_host_track[4][OP1_FX_BLOCK], fx_host_vol[4], fx_host_pan[4], fx_host_mute[4];
extern int fx_host_tracks, fx_host_pos;
extern op1_beat_t fx_host_beat;
static int16_t ft_words[8];
const int16_t *op1_host_shift_words_hook(int pos) { (void)pos; return ft_words; }
static int16_t ft_word(int percent) { return (int16_t)(((percent + 1) * 32768) / 102); }

/* The effect hears four tracks and something live. With sends `send` it must sound as it does with those tracks turned
 * down by as much before the mix. Answers the largest difference; *loud gets the effect's peak. keep: how
 * much of the dry sound the effect lets through at a sample, taken out before comparing (0: none, the effect alone). */
static int ft_difference(const op1_fx_t *fx, int pos, const int16_t *k, const int *send, double (*keep)(int at), int *loud)
{
    static int16_t out[2][2][200 * OP1_FX_BLOCK];
    static const double hz[4] = { 110, 331, 777, 2090 };
    for (int pass = 0; pass < 2; pass++) {
        for (int t = 0; t < 4; t++) ft_words[t] = ft_word(pass ? 100 : send[t]);
        for (int i = 0; i < 3; i++) memset(host_fx_scratch[i], 0, OP1_FX_SCRATCH_BYTES);
        fx->init(pos);
        int16_t l[OP1_FX_BLOCK], r[OP1_FX_BLOCK];
        for (int b = -60; b < 200; b++) {
            double dl[OP1_FX_BLOCK], dr[OP1_FX_BLOCK];
            for (int i = 0; i < OP1_FX_BLOCK; i++) {
                const double at = b < 0 ? 0 : (b * 64 + i) / 44100.0;
                double hx = b < 0 ? 0 : 3000 * sin(2 * M_PI * 1234 * at), hy = hx;
                for (int t = 0; t < 4; t++) {
                    fx_host_track[t][i] = (int16_t)(b < 0 ? 0 : 6000 * sin(2 * M_PI * hz[t] * at));
                    const double g = fx_host_track[t][i] * (fx_host_vol[t] / 32768.0) * (fx_host_mute[t] / 32768.0);
                    const double pl = fmin(1, 2 * (16384 - fx_host_pan[t]) / 32768.0), pr = fmin(1, 2 * (16384 + fx_host_pan[t]) / 32768.0);
                    hx += g * pl * (pass ? send[t] / 100.0 : 1); hy += g * pr * (pass ? send[t] / 100.0 : 1);
                }
                l[i] = (int16_t)lrint(hx); r[i] = (int16_t)lrint(hy); dl[i] = l[i]; dr[i] = r[i];
            }
            fx->render_stereo(pos, l, r, k);
            if (b < 0) continue;
            for (int i = 0; i < OP1_FX_BLOCK; i++) {
                const double kept = keep ? keep((b + 60) * 64 + i) : 0;
                out[pass][0][b * 64 + i] = (int16_t)lrint(l[i] - kept * dl[i]);
                out[pass][1][b * 64 + i] = (int16_t)lrint(r[i] - kept * dr[i]);
            }
        }
    }
    int worst = 0;
    *loud = 0;
    for (int side = 0; side < 2; side++)
        for (int i = 0; i < 200 * OP1_FX_BLOCK; i++) {
            const int d = abs(out[0][side][i] - out[1][side][i]);
            if (d > worst) worst = d;
            if (abs(out[1][side][i]) > *loud) *loud = abs(out[1][side][i]);
        }
    for (int t = 0; t < 4; t++) ft_words[t] = 0;
    return worst;
}
/* k: the knobs with the mix at its most */
static void ft_sends(const op1_fx_t *fx, const op1_screen_t *screen, const int16_t *k, double (*keep)(int at), int render)
{
    static const int sets[5][4] = { { 0, 100, 100, 100 }, { 100, 40, 100, 100 }, { 0, 0, 0, 0 }, { 60, 0, 20, 82 }, { 100, 100, 100, 0 } };
    int loud;
    fx_host_tracks = 1;
    fx_host_vol[1] = 20000; fx_host_pan[1] = 9000; fx_host_pan[2] = -16384; fx_host_mute[3] = 25000;
    for (int s = 0; s < 5; s++) {
        const int off = ft_difference(fx, OP1_FX_MASTER, k, sets[s], keep, &loud);
        CHECK(off < 40 && loud > 1000, "sends %d: the effect hears more or less of a track than it should (off by %d, peak %d)", s, off, loud);
    }
    CHECK(ft_difference(fx, 0, k, sets[2], keep, &loud) > 1000, "the sends work on the synth effect, where there is no tape");
    fx_host_tracks = 0;
    CHECK(ft_difference(fx, OP1_FX_MASTER, k, sets[2], keep, &loud) > 1000, "the sends take something out though op1r has no tracks to give");
    /* the page with Shift held, on the master and on the synth */
    host_shift = 1;
    for (int t = 0; t < 4; t++) ft_words[t] = ft_word(t == 1 ? 40 : t == 3 ? 0 : 100);
    for (int pos = 2; pos >= 0; pos -= 2) {
        fx_host_pos = pos;
        screen->init(0);
        screen->update(0, 16);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "shift, position %d: no lines, or lines off the screen", pos);
        if (render && pos) pt_frame("shift held");
    }
    host_shift = 0; fx_host_pos = 0;
    for (int t = 0; t < 4; t++) ft_words[t] = 0;
}
#endif
