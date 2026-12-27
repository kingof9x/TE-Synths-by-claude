/* Host test of clawd blot: python3 build.py check blot. The sound engine is op1r's blot, which op1r tests itself
 * (harness/blot_test.c there); this checks that it still sounds here and that the screen draws. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_clawdblot;
extern const op1_screen_t SCREEN_clawdblot;
extern volatile int16_t ac_level[];

int main(int argc, char **argv)
{
    pt_init();
    int16_t k[8] = { 9000, 22000, 18000, 9000 }, out[OP1_BLOCK];
    void *v = OP1_VOICE(0);
    CHECK(pt_synth_note(&ENGINE_clawdblot, 36, 127, k, 200) > 4000, "no sound at the default knobs");
    for (int m = 0; m < 128; m++) {                                      /* every knob and Shift word at both ends */
        int16_t e[8] = { 0 };
        for (int i = 0; i < 7; i++) e[i < 4 ? i : i + 1] = (int16_t)(m >> i & 1 ? 32767 : 0);
        pt_synth_note(&ENGINE_clawdblot, m & 1 ? 24 : 96, m & 2 ? 127 : 60, e, 40);
    }
    SCREEN_clawdblot.init(0);
    static const int16_t states[4][8] = { { 9000, 22000, 18000, 9000 }, { 9000, 22000, 18000, 9000 }, { 0 },
                                          { 32767, 32767, 32767, 32767, 0, 32767, 32767, 32767 } };
    static const char *labels[4] = { "defaults, idle", "defaults, an accented note", "all knobs min, idle", "all max, note, Shift held" };
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) host_knobs[0][i] = states[s][i];
        memset(host_voice_mem, 0, sizeof host_voice_mem);
        for (int i = 0; i < 6; i++) ac_level[i] = 0;
        for (int f = 0; f < 3; f++) SCREEN_clawdblot.update(0, 16);
        if (s & 1) {
            for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(36, OP1_VOICE_RATE);
            host_voice_vel[0] = 127 << 8;
            ENGINE_clawdblot.note_on(v, states[s]);
            for (int b = 0; b < 6; b++) ENGINE_clawdblot.render(v, out, states[s]);
        }
        host_shift = s == 3;
        for (int f = 0; f < 4; f++) SCREEN_clawdblot.update(0, 16);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
    }
    host_shift = 0;
    return pt_done();
}
