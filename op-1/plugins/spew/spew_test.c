/* Host test of spew: `python3 build.py check spew` builds it with the plugin's sources (ASan + UBSan) and
 * runs it; any FAIL line, sanitizer report or nonzero exit fails the check. With the argument "render" it also
 * prints screen frames (JSON) for the preview PNG. */
#include "harness/plugin_test.h"
#include "../../common/fx_test.h"
#include "../../common/fxcore.h"
extern const op1_fx_t FX_spew;
extern const op1_screen_t SCREEN_spew;

static int16_t word(int entry, int n) { return op1_fx_list_word(entry, n, 0, 32767); }

/* the dry sound under the effect at full mix: 0.42 down once the input is open, 41 of 32767 a sample */
static double spew_keeps(int at) { return 1 - 0.42 * fmin(1, 41.0 * (at + 1) / 32767); }

int main(int argc, char **argv)
{
    pt_init();
    static int16_t l[88320], r[88320];
    fx_host_beat.len = 22050 << 14;                           /* 120 bpm */
    fx_host_beat.step = 0x100000;

    /* 8 s at 120 bpm with the beat clock running: a step every sixteenth, on the beat's own grid */
    int16_t k[8] = { 16384, 18022, 16384, 32767 };
    FX_spew.init(2);
    extern unsigned spew_test_steps(int pos);
    for (int b = 0; b < 5512; b++) {
        for (int i = 0; i < OP1_FX_BLOCK; i++) l[i] = r[i] = (int16_t)((i + b) & 16 ? 20000 : -20000);
        fx_host_beat.next = fx_host_beat.len - (int32_t)(((int64_t)b * 64 * 16384) % fx_host_beat.len);
        FX_spew.render_stereo(2, l, r, k);
    }
    CHECK(spew_test_steps(2) >= 63 && spew_test_steps(2) <= 66, "8 s at 120 bpm is not 64 steps (%u)", spew_test_steps(2));
    /* every rate steps as often as its name says, on the beat clock and by its own count; and with the tape running, a
     * step falls on each multiple of it from the tape's start */
    for (int n = 0; n < FXC_RATES; n++) {
        int16_t e[8] = { 16384, 18022, word(n, FXC_RATES), 32767 };
        const int want = 16 * 96 / fxc_rate_ticks[n];
        for (int mode = 0; mode < 3; mode++) {             /* counted, clock, clock on the tape from its 7th beat on */
            const int64_t from = mode == 2 ? 7 * 22050 : 0;
            fx_host_beat.step = mode ? 0x100000 : 0;
            fx_host_beat.follows_tape = mode == 2;
            FX_spew.init(2);
            unsigned had = 0, off = 0;
            for (int b = 0; b < 5512; b++) {
                const int64_t at = from + b * 64;
                for (int i = 0; i < OP1_FX_BLOCK; i++) l[i] = r[i] = 1000;
                fx_host_beat.next = fx_host_beat.len - (int32_t)((at * 16384) % fx_host_beat.len);
                fx_host_beat.tape_pos = (int32_t)at;
                FX_spew.render_stereo(2, l, r, e);
                if (spew_test_steps(2) != had && b) {
                    const double step = 22050.0 * fxc_rate_ticks[n] / 96, late = fmod(at + 1, step);
                    if (mode && late > 66 + 8) off++;
                }
                had = spew_test_steps(2);
            }
            CHECK(abs((int)had - want) <= 2 + want / 100, "rate %s, mode %d: %u steps, not %d", fxc_rate_name[n], mode, had, want);
            CHECK(!off, "rate %s, mode %d: %u steps off the grid", fxc_rate_name[n], mode, off);
        }
    }
    fx_host_beat.follows_tape = 0; fx_host_beat.tape_pos = 0;
    /* the clock standing still (tape stopped): it counts the steps itself */
    fx_host_beat.step = 0;
    FX_spew.init(0);
    pt_fx_run(&FX_spew, 0, k, 5512, 16000);
    CHECK(spew_test_steps(0) >= 63 && spew_test_steps(0) <= 66, "with the clock standing still it does not count 64 steps (%u)", spew_test_steps(0));
    fx_host_beat.step = 0x100000; fx_host_beat.next = 0;
    /* released (a press of the blue knob): nothing more goes in, the tail dies, the sound goes out as it came */
    int16_t most[8] = { 32767, 32767, 16384, 32767 };
    FX_spew.init(0);
    pt_fx_run(&FX_spew, 0, most, 1000, 32767);
    op1_fx_page[0][0] = 1;
    pt_fx_run(&FX_spew, 0, most, 689 * 4, 32767);
    int16_t buf2[OP1_FX_BLOCK], in2[OP1_FX_BLOCK];
    for (int i = 0; i < OP1_FX_BLOCK; i++) in2[i] = buf2[i] = (int16_t)(i * 500 - 16000);
    FX_spew.render(0, buf2, most);
    CHECK(!memcmp(buf2, in2, sizeof buf2), "released for 4 s, the sound does not go out as it came");
    op1_fx_page[0][0] = 0;

    /* every position: sound passes, silence stays silent; mix 0 passes the input unchanged */
    for (int pos = 0; pos < 3; pos++) {
        int16_t d[8] = { 16384, 18022, 16384, 32767 };
        FX_spew.init(pos);
        CHECK(pt_fx_run(&FX_spew, pos, d, 300, 16000) > 1000, "position %d: no sound through the FX", pos);
        FX_spew.init(pos);
        CHECK(pt_fx_run(&FX_spew, pos, d, 300, 0) == 0, "position %d: output from silence", pos);
    }
    int16_t dry[8] = { 16384, 32767, 16384, 0 }, buf[OP1_FX_BLOCK], in[OP1_FX_BLOCK];
    FX_spew.init(0);
    for (int i = 0; i < OP1_FX_BLOCK; i++) in[i] = buf[i] = (int16_t)(i * 500 - 16000);
    FX_spew.render(0, buf, dry);
    CHECK(!memcmp(buf, in, sizeof buf), "mix 0 changes the input");
    /* every knob at both ends, full-scale input, slow and fast tempo, mono and stereo: the sanitizers catch overflows */
    for (int m = 0; m < 32; m++) {
        int16_t e[8] = { 0 };
        for (int i = 0; i < 4; i++) e[i] = (int16_t)(m >> i & 1 ? 32767 : 0);
        fx_host_beat.len = m & 16 ? 2646000 / 20 * 16384 : 2646000 / 300 * 16384;
        FX_spew.init(0); FX_spew.init(2);
        for (int b = 0; b < 300; b++) {
            for (int i = 0; i < OP1_FX_BLOCK; i++) l[i] = r[i] = (int16_t)((i + b) & 32 ? 32767 : -32768);
            FX_spew.render_stereo(2, l, r, e);
            FX_spew.render(0, l, e);
            fx_host_beat.next = (fx_host_beat.next + 7 * 0x100000) % fx_host_beat.len;
        }
    }
    fx_host_beat.len = 22050 << 14; fx_host_beat.next = 0;

    /* screen: inside the 320 x 160 frame at any knob position, and no more lines than the busiest screen here (acid rain: 931), while a beat plays */
    SCREEN_spew.init(0);
    static const int16_t states[4][4] = { { 16384, 18022, 16384, 32767 }, { 0, 0, 0, 16384 }, { 23000, 26000, 20000, 32767 }, { 32767, 32767, 32767, 32767 } };
    static const char *labels[4] = { "defaults", "all knobs min", "more of everything", "all knobs max" };
    for (int s = 0; s < 4; s++) {
        int most = 0, inside = 1, drawn = 1;
        for (int i = 0; i < 4; i++) host_fx_knobs[0][i] = states[s][i];
        FX_spew.init(0);
        for (int f = 0; f < 700; f++) {                      /* 11 s at 16 ms */
            pt_fx_run(&FX_spew, 0, host_fx_knobs[0], 11, f % 12 < 4 ? 16000 : 3000);
            fx_host_beat.next = fx_host_beat.len - (int32_t)(((int64_t)f * 11 * 64 * 16384) % fx_host_beat.len);
            pt_frame_start();
            SCREEN_spew.update(0, 16);
            if (pt_nlines > most) most = pt_nlines;
            inside &= pt_lines_on_screen();
            drawn &= pt_nlines > 0;
            if (argc > 1 && !strcmp(argv[1], "render") && (f == 200 || f == 330 || f == 480)) pt_frame(labels[s]);
        }
        fprintf(stderr, "screen (%s): at most %d lines a frame\n", labels[s], most);
        CHECK(drawn && inside, "screen (%s): no lines, or lines off the screen", labels[s]);
        CHECK(most <= 930, "screen (%s): %d lines a frame", labels[s], most);
    }
    op1_fx_page[0][0] = 1;                                    /* released: after 3 s nothing flies any more */
    int least = 0;
    for (int f = 0; f < 200; f++) {
        pt_fx_run(&FX_spew, 0, host_fx_knobs[0], 11, 16000);
        pt_frame_start();
        SCREEN_spew.update(0, 16);
        least = pt_nlines;
    }
    if (argc > 1 && !strcmp(argv[1], "render")) pt_frame("released");
    CHECK(least < 420, "released, the screen still draws %d lines", least);
    op1_fx_page[0][0] = 0;

    static const int16_t wet[8] = { 16384, 18022, 16384, 32767 };
    ft_sends(&FX_spew, &SCREEN_spew, wet, spew_keeps, argc > 1 && !strcmp(argv[1], "render"));
    return pt_done();
}
