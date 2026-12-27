/* Host test of 808 bass: `python3 build.py check bass808` builds it with the plugin's sources (ASan + UBSan) and runs
 * it; any FAIL line, sanitizer report or nonzero exit fails the check. With the argument "render" it also prints
 * screen frames (JSON) for the preview PNG. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_bass808;
extern const op1_screen_t SCREEN_bass808;

static int peak_of(const int16_t *o) { int p = 0; for (int i = 0; i < OP1_BLOCK; i++) if (abs(o[i]) > p) p = abs(o[i]); return p; }

int main(int argc, char **argv)
{
    pt_init();
    int16_t k[8] = { 16000, 18000, 8000, 24000 };             /* plugin.json "defaults" */
    int16_t out[OP1_BLOCK];
    void *v = OP1_VOICE(0);

    /* a voice object that never had a note is silent, whatever bytes it holds */
    memset(host_voice_mem, 0x5A, sizeof host_voice_mem);
    ENGINE_bass808.render(v, out, k);
    CHECK(peak_of(out) == 0, "sound from a voice before its first note");

    CHECK(pt_synth_note(&ENGINE_bass808, 36, 127, k, 300) > 8000, "no sound at the default knobs");
    CHECK(pt_synth_note(&ENGINE_bass808, 36, 1, k, 100) < 600, "velocity 1 is not quiet");

    /* decay: at the shortest setting the note is gone after 0.3 s, at the longest it still rings after 2 s */
    int16_t shortk[8] = { 16000, 0, 8000, 24000 }, longk[8] = { 16000, 32767, 8000, 24000 };
    pt_synth_note(&ENGINE_bass808, 36, 127, shortk, 207);
    ENGINE_bass808.render(v, out, shortk);
    CHECK(peak_of(out) < 200, "shortest decay still sounds after 0.3 s (%d)", peak_of(out));
    pt_synth_note(&ENGINE_bass808, 36, 127, longk, 1378);
    ENGINE_bass808.render(v, out, longk);
    CHECK(peak_of(out) > 8000, "longest decay is gone after 2 s (%d)", peak_of(out));

    /* punch: the first 5 ms cross zero more often with the punch up */
    int zc[2];
    for (int t = 0; t < 2; t++) {
        int16_t pk[8] = { (int16_t)(t ? 32767 : 0), 18000, 0, 32767 };
        for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(48, OP1_VOICE_RATE);
        host_voice_vel[0] = 127 << 8;
        ENGINE_bass808.note_on(v, pk);
        zc[t] = 0; int last = 0;
        for (int b = 0; b < 4; b++) {
            ENGINE_bass808.render(v, out, pk);
            for (int i = 0; i < OP1_BLOCK; i++) { int s = out[i] > 0; if (s != last) zc[t]++; last = s; }
        }
    }
    CHECK(zc[1] > zc[0] + 1, "punch does not raise the starting pitch (%d vs %d crossings)", zc[1], zc[0]);

    /* every knob and Shift word at both ends, low and high notes, soft and hard: the sanitizers catch overflows */
    for (int m = 0; m < 128; m++)
        for (int n = 12; n <= 120; n += 54) {
            int16_t e[8] = { 0 };
            for (int i = 0; i < 7; i++) e[i < 4 ? i : i + 1] = (int16_t)(m >> i & 1 ? 32767 : 0);
            pt_synth_note(&ENGINE_bass808, n, n & 1 ? 1 : 127, e, 40);
        }

    /* screen: draws inside the 320 x 160 frame at any knob position, idle and with a note */
    SCREEN_bass808.init(0);
    static const int16_t states[4][8] = { { 16000, 18000, 8000, 24000 }, { 16000, 18000, 8000, 24000 }, { 0 },
                                          { 32767, 32767, 32767, 32767, 0, 32767, 32767, 32767 } };
    static const char *labels[4] = { "defaults, idle", "defaults, note just played", "all knobs min, idle", "all max, note, Shift held" };
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) host_knobs[0][i] = states[s][i];
        memset(host_voice_mem, 0, sizeof host_voice_mem);
        extern volatile int16_t b8_level[], b8_pitch[];
        for (int i = 0; i < 6; i++) b8_level[i] = b8_pitch[i] = 0;
        if (s & 1) {
            for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(36, OP1_VOICE_RATE);
            ENGINE_bass808.note_on(v, states[s]);
            for (int b = 0; b < 12; b++) ENGINE_bass808.render(v, out, states[s]);
        }
        host_shift = s == 3;
        for (int f = 0; f < 30; f++) SCREEN_bass808.update(0, 16);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
    }
    host_shift = 0;
    return pt_done();
}
