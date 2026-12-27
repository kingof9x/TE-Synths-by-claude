/* Host test of sync delay: `python3 build.py check syncdelay` builds it with the plugin's sources (ASan + UBSan) and
 * runs it; any FAIL line, sanitizer report or nonzero exit fails the check. With the argument "render" it also
 * prints screen frames (JSON) for the preview PNG. */
#include "harness/plugin_test.h"
#include "../../common/fx_test.h"
extern const op1_fx_t FX_syncdelay;
extern const op1_screen_t SCREEN_syncdelay;

static int16_t word(int entry, int n) { return op1_fx_list_word(entry, n, 0, 32767); }
static int first(const int16_t *x, int n) { for (int i = 0; i < n; i++) if (x[i]) return i; return n; }

int main(int argc, char **argv)
{
    pt_init();
    static int16_t l[44160], r[44160];
    fx_host_beat.len = 22050 << 14;                           /* 120 bpm */
    fx_host_beat.step = 0x100000;

    /* a click, all wet, on the synth (mono): back after an eighth (11025 samples), then softer by the feedback */
    int16_t k[8] = { word(5, 11), 17246, 32767, 32767 };      /* 1/8, feedback 50 % */
    FX_syncdelay.init(0);
    memset(l, 0, sizeof l); l[0] = 16000;
    for (int at = 0; at < 44160; at += 64) FX_syncdelay.render(0, l + at, k);
    CHECK(first(l, 44160) == 11025 && abs(l[11025] - 16000) < 3 && abs(l[22050] - 8000) < 6, "mono: a click repeats after an eighth, half as loud each time (%d: %d %d)", first(l, 44160), l[11025], l[22050]);

    /* on the master (stereo): left after one time, right after two */
    FX_syncdelay.init(2);
    memset(l, 0, sizeof l); memset(r, 0, sizeof r); l[0] = r[0] = 16000;
    for (int at = 0; at < 44160; at += 64) FX_syncdelay.render_stereo(2, l + at, r + at, k);
    CHECK(first(l, 44160) == 11025 && first(r, 44160) == 22050, "master: left after one time, right after two (%d, %d)", first(l, 44160), first(r, 44160));

    /* every note length at 120 bpm (mono: 2 s of line) */
    static const int want[11] = { 2756, 3675, 5512, 7350, 8268, 11025, 14700, 16537, 22050, 33075, 44100 };
    for (int e = 0; e < 11; e++) {
        static int16_t x[88320];
        int16_t t[8] = { word(e, 11), 0, 0, 32767 };
        FX_syncdelay.init(1);
        memset(x, 0, sizeof x); x[0] = 16000;
        for (int at = 0; at < 88320; at += 64) FX_syncdelay.render(1, x + at, t);
        CHECK(abs(first(x, 88320) - want[e]) <= 1, "length %d: %d samples, not %d", e, first(x, 88320), want[e]);
    }
    /* no clock yet: 120 bpm */
    fx_host_beat.len = 0;
    FX_syncdelay.init(0);
    memset(l, 0, sizeof l); l[0] = 16000;
    for (int at = 0; at < 44160; at += 64) FX_syncdelay.render(0, l + at, k);
    CHECK(first(l, 44160) == 11025, "without a beat clock it plays at 120 bpm (%d)", first(l, 44160));
    fx_host_beat.len = 22050 << 14;

    /* every position: sound passes, silence stays silent; mix 0 passes the input unchanged */
    for (int pos = 0; pos < 3; pos++) {
        int16_t d[8] = { word(7, 11), 15520, 32767, 9830 };
        FX_syncdelay.init(pos);
        CHECK(pt_fx_run(&FX_syncdelay, pos, d, 300, 16000) > 1000, "position %d: no sound through the FX", pos);
        FX_syncdelay.init(pos);
        CHECK(pt_fx_run(&FX_syncdelay, pos, d, 300, 0) == 0, "position %d: output from silence", pos);
    }
    int16_t dry[8] = { word(5, 11), 31000, 32767, 0 }, buf[OP1_FX_BLOCK], in[OP1_FX_BLOCK];
    FX_syncdelay.init(0);
    for (int i = 0; i < OP1_FX_BLOCK; i++) in[i] = buf[i] = (int16_t)(i * 500 - 16000);
    FX_syncdelay.render(0, buf, dry);
    CHECK(!memcmp(buf, in, sizeof buf), "mix 0 changes the input");
    /* every knob at both ends, full-scale input, slow and fast tempo: the sanitizers catch overflows */
    for (int m = 0; m < 32; m++) {
        int16_t e[8] = { 0 };
        for (int i = 0; i < 4; i++) e[i] = (int16_t)(m >> i & 1 ? 32767 : 0);
        fx_host_beat.len = m & 16 ? 2646000 / 20 * 16384 : 2646000 / 300 * 16384;
        FX_syncdelay.init(2);
        CHECK(pt_fx_run(&FX_syncdelay, 2, e, 200, 32767) <= 32767, "out of range");
        for (int b = 0; b < 100; b++) {
            for (int i = 0; i < OP1_FX_BLOCK; i++) l[i] = r[i] = (int16_t)(i & 1 ? 32767 : -32768);
            FX_syncdelay.render_stereo(2, l, r, e);
        }
    }
    fx_host_beat.len = 22050 << 14;

    /* screen: draws inside the 320 x 160 frame at any knob position, with no more lines than the busiest
     * screen here (acid rain: 931), while a beat plays */
    fx_host_pos = OP1_FX_MASTER;
    SCREEN_syncdelay.init(0);
    static const int16_t states[3][4] = { { 22937, 15520, 32767, 9830 }, { 0, 32767, 0, 32767 }, { 32767, 32767, 32767, 32767 } };
    static const char *labels[3] = { "defaults", "short and many", "long" };
    for (int s = 0; s < 3; s++) {
        for (int i = 0; i < 4; i++) host_fx_knobs[0][i] = states[s][i];
        FX_syncdelay.init(OP1_FX_MASTER);
        int most = 0, inside = 1, drawn = 1;
        for (int f = 0; f < 700; f++) {                      /* 11 s at 16 ms */
            pt_fx_run(&FX_syncdelay, OP1_FX_MASTER, host_fx_knobs[0], 11, f % 30 == 0 ? 16000 : 0);
            pt_frame_start();
            SCREEN_syncdelay.update(0, 16);
            if (pt_nlines > most) most = pt_nlines;
            inside &= pt_lines_on_screen();
            drawn &= pt_nlines > 0;
            if (argc > 1 && !strcmp(argv[1], "render") && (f == 209 || f == 219 || f == 440)) pt_frame(labels[s]);
        }
        fprintf(stderr, "screen (%s): at most %d lines a frame\n", labels[s], most);
        CHECK(drawn && inside, "screen (%s): no lines, or lines off the screen", labels[s]);
        CHECK(most <= 930, "screen (%s): %d lines a frame", labels[s], most);
    }
    static const int16_t wet[8] = { 1000, 15000, 32767, 32767 };
    ft_sends(&FX_syncdelay, &SCREEN_syncdelay, wet, 0, argc > 1 && !strcmp(argv[1], "render"));
    return pt_done();
}
