/* Host test of macro osc: python3 build.py check macroosc. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_macroosc;
extern const op1_screen_t SCREEN_macroosc;
extern volatile int16_t mo_level[];

static int peak_of(const int16_t *o) { int p = 0; for (int i = 0; i < OP1_BLOCK; i++) if (abs(o[i]) > p) p = abs(o[i]); return p; }
#define MODEL(m) ((int16_t)((m) * 4096 + 2048))

/* upward zero crossings in 50 blocks of note 69 (440 Hz): 31.9 cycles */
static int cycles(const int16_t *k)
{
    int16_t out[OP1_BLOCK];
    void *v = OP1_VOICE(0);
    for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(69, OP1_VOICE_RATE);
    host_voice_vel[0] = 127 << 8;
    ENGINE_macroosc.note_on(v, k);
    int n = 0, last = 0;
    for (int b = 0; b < 50; b++) {
        ENGINE_macroosc.render(v, out, k);
        for (int i = 0; i < OP1_BLOCK; i++) { int s = out[i] > 0; if (s && !last) n++; last = s; }
    }
    return n;
}

int main(int argc, char **argv)
{
    pt_init();
    int16_t out[OP1_BLOCK];
    void *v = OP1_VOICE(0);
    int16_t k[8] = { 1000, 12000, 8000, 28000 };

    memset(host_voice_mem, 0x5A, sizeof host_voice_mem);
    ENGINE_macroosc.render(v, out, k);
    CHECK(peak_of(out) == 0, "sound from a voice before its first note");

    /* every model sounds, at a level in the same range */
    for (int m = 0; m < 8; m++) {
        int16_t mk[8] = { MODEL(m), 12000, 8000, 32767 };
        int p = pt_synth_note(&ENGINE_macroosc, 48, 127, mk, 60);
        CHECK(p > 5000, "model %d is quiet (%d)", m + 1, p);
        CHECK(pt_synth_note(&ENGINE_macroosc, 48, 1, mk, 30) < 1200, "model %d: velocity 1 is not quiet", m + 1);
    }
    /* pitch: the plain models and the string play the note */
    static const int16_t plain[5][8] = { { MODEL(0), 0, 0, 32767 }, { MODEL(1), 0, 0, 32767 }, { MODEL(3), 0, 0, 32767 },
                                         { MODEL(4), 0, 9000, 32767 }, { MODEL(2), 0, 32767, 32767 } };
    for (int i = 0; i < 5; i++) { int c = cycles(plain[i]); CHECK(c >= 31 && c <= 33, "pitch %d: %d cycles of A 440 in 72.6 ms, not 32", i, c); }
    /* the pluck dies away; with the ring up it lasts longer */
    int16_t pk[8] = { MODEL(6), 0, 16000, 32767 }, pl[8] = { MODEL(6), 32767, 16000, 32767 };
    pt_synth_note(&ENGINE_macroosc, 57, 127, pk, 1378); ENGINE_macroosc.render(v, out, pk);
    int p_short = peak_of(out);
    pt_synth_note(&ENGINE_macroosc, 57, 127, pl, 1378); ENGINE_macroosc.render(v, out, pl);
    CHECK(peak_of(out) > p_short * 2 && p_short < 3000, "pluck after 2 s: %d short, %d long", p_short, peak_of(out));

    /* every model with every knob at both ends, low and high notes */
    for (int m = 0; m < 8; m++)
        for (int e = 0; e < 8; e++)
            for (int n = 0; n <= 127; n += 127) {
                int16_t x[8] = { MODEL(m), (int16_t)(e & 1 ? 32767 : 0), (int16_t)(e & 2 ? 32767 : 0), (int16_t)(e & 4 ? 32767 : 0) };
                pt_synth_note(&ENGINE_macroosc, n, 127, x, 40);
                pt_synth_note(&ENGINE_macroosc, 60, 127, x, 40);
            }

    SCREEN_macroosc.init(0);
    static const int16_t states[4][8] = { { 1000, 12000, 8000, 28000 }, { 6000, 24000, 20000, 28000 }, { 18000, 0, 0, 0 },
                                          { 32767, 32767, 32767, 32767 } };
    static const char *labels[4] = { "saw sq, idle", "super, note playing", "fm, knobs min", "noise, all max, note playing" };
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) host_knobs[0][i] = states[s][i];
        memset(host_voice_mem, 0, sizeof host_voice_mem);
        for (int i = 0; i < 6; i++) mo_level[i] = 0;
        if (s & 1) {
            for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(48, OP1_VOICE_RATE);
            host_voice_vel[0] = 127 << 8;
            ENGINE_macroosc.note_on(v, states[s]);
            for (int b = 0; b < 12; b++) ENGINE_macroosc.render(v, out, states[s]);
        }
        for (int f = 0; f < 30; f++) SCREEN_macroosc.update(0, 16);
        CHECK(pt_nlines <= 930, "screen (%s): %d lines a frame, more than 930", labels[s], pt_nlines);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
    }
    return pt_done();
}
