/* Host test of tape echo: `python3 build.py check tapeecho` builds it with the plugin's sources (ASan + UBSan) and
 * runs it; any FAIL line, sanitizer report or nonzero exit fails the check. With the argument "render" it also
 * prints screen frames (JSON) for the preview PNG. */
#include "harness/plugin_test.h"
#include "../../common/fx_test.h"
extern const op1_fx_t FX_tapeecho;
extern const op1_screen_t SCREEN_tapeecho;

static int16_t word(int entry, int n) { return op1_fx_list_word(entry, n, 0, 32767); }

int main(int argc, char **argv)
{
    pt_init();
    static int16_t l[88320], r[88320];
    fx_host_beat.len = 22050 << 14;                           /* 120 bpm */
    fx_host_beat.step = 0x100000;

    /* a burst, all wet: back after about an eighth (11025 samples), each repeat softer; both sides alike on the master */
    int16_t k[8] = { word(5, 11), 19660, 16384, 32767 };
    FX_tapeecho.init(2);
    memset(l, 0, sizeof l); memset(r, 0, sizeof r);
    for (int i = 0; i < 400; i++) l[i] = r[i] = (int16_t)(16000 * sin(2 * M_PI * 440 * i / 44100.0));
    for (int at = 0; at < 88320; at += 64) FX_tapeecho.render_stereo(2, l + at, r + at, k);
    int first = 0, p1 = 0, p2 = 0, p3 = 0;
    while (first < 88320 && abs(l[first]) < 40) first++;
    for (int i = 10900; i < 11700; i++) if (abs(l[i]) > p1) p1 = abs(l[i]);
    for (int i = 21900; i < 22800; i++) if (abs(l[i]) > p2) p2 = abs(l[i]);
    for (int i = 32900; i < 33900; i++) if (abs(l[i]) > p3) p3 = abs(l[i]);
    CHECK(first > 10900 && first < 11150, "a burst comes back after about an eighth (%d of 11025)", first);
    CHECK(p1 > 5000 && p2 < p1 && p3 < p2 && p3 > 500, "the repeats die away (%d %d %d)", p1, p2, p3);
    CHECK(!memcmp(l, r, sizeof l), "master: both sides hear the same");
    /* the most feedback: the tail still reaches exact silence */
    int16_t most[8] = { word(2, 11), 32767, 16384, 32767 };
    FX_tapeecho.init(0);
    pt_fx_run(&FX_tapeecho, 0, most, 2000, 32767);
    pt_fx_run(&FX_tapeecho, 0, most, 689 * 150, 0);
    CHECK(pt_fx_run(&FX_tapeecho, 0, most, 689, 0) == 0, "at the most feedback the tail does not reach silence");

    /* every position: sound passes, silence stays silent; mix 0 passes the input unchanged */
    for (int pos = 0; pos < 3; pos++) {
        int16_t d[8] = { word(7, 11), 18390, 11468, 11468 };
        FX_tapeecho.init(pos);
        CHECK(pt_fx_run(&FX_tapeecho, pos, d, 300, 16000) > 1000, "position %d: no sound through the FX", pos);
        FX_tapeecho.init(pos);
        CHECK(pt_fx_run(&FX_tapeecho, pos, d, 300, 0) == 0, "position %d: output from silence", pos);
    }
    int16_t dry[8] = { 16384, 32767, 16384, 0 }, buf[OP1_FX_BLOCK], in[OP1_FX_BLOCK];
    FX_tapeecho.init(0);
    for (int i = 0; i < OP1_FX_BLOCK; i++) in[i] = buf[i] = (int16_t)(i * 500 - 16000);
    FX_tapeecho.render(0, buf, dry);
    CHECK(!memcmp(buf, in, sizeof buf), "mix 0 changes the input");
    /* every knob at both ends, full-scale input, slow and fast tempo, mono and stereo: the sanitizers catch overflows */
    for (int m = 0; m < 32; m++) {
        int16_t e[8] = { 0 };
        for (int i = 0; i < 4; i++) e[i] = (int16_t)(m >> i & 1 ? 32767 : 0);
        fx_host_beat.len = m & 16 ? 2646000 / 20 * 16384 : 2646000 / 300 * 16384;
        FX_tapeecho.init(0); FX_tapeecho.init(2);
        for (int b = 0; b < 300; b++) {
            for (int i = 0; i < OP1_FX_BLOCK; i++) l[i] = r[i] = (int16_t)((i + b) & 32 ? 32767 : -32768);
            FX_tapeecho.render_stereo(2, l, r, e);
            FX_tapeecho.render(0, l, e);
            fx_host_beat.next = (fx_host_beat.next + 7 * 0x100000) % fx_host_beat.len;
        }
    }
    fx_host_beat.len = 22050 << 14; fx_host_beat.next = 0;

    /* screen: draws inside the 320 x 160 frame at any knob position, with no more lines than the busiest
     * screen here (acid rain: 931), while a beat plays */
    SCREEN_tapeecho.init(0);
    static const int16_t states[3][4] = { { 22937, 18390, 11468, 11468 }, { 0, 0, 0, 0 }, { 32767, 32767, 32767, 32767 } };
    static const char *labels[3] = { "defaults", "all knobs min", "all knobs max" };
    for (int s = 0; s < 3; s++) {
        for (int i = 0; i < 4; i++) host_fx_knobs[0][i] = states[s][i];
        FX_tapeecho.init(0);
        int most = 0, inside = 1, drawn = 1;
        for (int f = 0; f < 700; f++) {                      /* 11 s at 16 ms */
            pt_fx_run(&FX_tapeecho, 0, host_fx_knobs[0], 11, f % 30 == 0 ? 16000 : 0);
            pt_frame_start();
            SCREEN_tapeecho.update(0, 16);
            if (pt_nlines > most) most = pt_nlines;
            inside &= pt_lines_on_screen();
            drawn &= pt_nlines > 0;
            if (argc > 1 && !strcmp(argv[1], "render") && (f == 209 || f == 219 || f == 440)) pt_frame(labels[s]);
        }
        fprintf(stderr, "screen (%s): at most %d lines a frame\n", labels[s], most);
        CHECK(drawn && inside, "screen (%s): no lines, or lines off the screen", labels[s]);
        CHECK(most <= 930, "screen (%s): %d lines a frame", labels[s], most);
    }
    static const int16_t wet[8] = { 1000, 15000, 16384, 32767 };
    ft_sends(&FX_tapeecho, &SCREEN_tapeecho, wet, 0, argc > 1 && !strcmp(argv[1], "render"));
    return pt_done();
}
