/* Host test of acid rain: `python3 build.py check acidrain` (ASan + UBSan). With "render": screen frames as JSON. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_acidrain;
extern const op1_screen_t SCREEN_acidrain;
extern volatile uint8_t ar_lane[16];
extern volatile uint32_t ar_count;

static int16_t out[OP1_BLOCK];
static int peak_of(void) { int p = 0; for (int i = 0; i < OP1_BLOCK; i++) if (abs(out[i]) > p) p = abs(out[i]); return p; }
static void pitch(int midi) { for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(midi, OP1_VOICE_RATE); }
/* crossings of zero going up over `blocks` blocks of voice vi */
static int cycles(int vi, const int16_t *k, int blocks)
{
    int n = 0, last = 0;
    for (int b = 0; b < blocks; b++) {
        ENGINE_acidrain.render(OP1_VOICE(vi), out, k);
        for (int i = 0; i < OP1_BLOCK; i++) { int s = out[i] > 0; if (s && !last) n++; last = s; }
    }
    return n;
}

int main(int argc, char **argv)
{
    pt_init();
    /* knobs, selector, then the Shift words: wave, sub, pH */
    int16_t k[8] = { 9000, 22000, 18000, 9000, 0, 0, 0, 0 };
    for (int i = 0; i < 6; i++) host_voice_vel[i] = 80 << 8;

    memset(host_voice_mem, 0x5A, sizeof host_voice_mem);
    ENGINE_acidrain.render(OP1_VOICE(0), out, k);
    CHECK(peak_of() == 0, "sound from a voice before its first note");

    CHECK(pt_synth_note(&ENGINE_acidrain, 36, 80, k, 300) > 6000, "no sound at the default knobs");

    /* accent: a hard note is louder */
    int plain = pt_synth_note(&ENGINE_acidrain, 36, 80, k, 60);
    CHECK((ar_lane[(ar_count - 1) & 15] & 1) == 0, "velocity 80 is an accent");
    int loud = pt_synth_note(&ENGINE_acidrain, 36, 127, k, 60);
    CHECK(ar_lane[(ar_count - 1) & 15] & 1, "velocity 127 is not an accent");
    CHECK(loud > plain + plain / 8, "an accented note is not louder (%d vs %d)", loud, plain);
    for (int i = 0; i < 6; i++) host_voice_vel[i] = 80 << 8;

    /* slide: a note over a held one starts near the old pitch and ends on its own */
    int16_t sl[8] = { 20000, 0, 0, 20000, 0, 0, 0, 0 };
    pitch(48); ENGINE_acidrain.note_off(OP1_VOICE(0)); ENGINE_acidrain.note_on(OP1_VOICE(0), sl);
    int low = cycles(0, sl, 40);
    pitch(60); ENGINE_acidrain.note_on(OP1_VOICE(0), sl);
    int first = cycles(0, sl, 8), settled;
    CHECK(ar_lane[(ar_count - 1) & 15] & 2, "a note over a held one does not slide");
    cycles(0, sl, 300);
    settled = cycles(0, sl, 40);
    CHECK(settled > low * 2 - 3 && settled < low * 2 + 3, "a slide does not end on the played note (%d cycles, %d an octave below)", settled, low);
    CHECK(first * 5 < settled - 2, "a slide starts on the new pitch at once (%d cycles in 8 blocks, %d in 40 settled)", first, settled);
    /* a gap before the note: it starts on its own pitch */
    pitch(48); ENGINE_acidrain.note_off(OP1_VOICE(0)); ENGINE_acidrain.note_on(OP1_VOICE(0), sl); cycles(0, sl, 40);
    ENGINE_acidrain.note_off(OP1_VOICE(0));
    pitch(60); ENGINE_acidrain.note_on(OP1_VOICE(0), sl);
    int direct = cycles(0, sl, 8);
    CHECK(direct * 5 >= settled - 4, "a note after a gap glides (%d cycles in 8 blocks)", direct);

    /* wave and sub: a square and an octave below change the sound; the sub adds energy at half the pitch */
    int16_t sq[8] = { 32767, 0, 0, 20000, 0, 32767, 0, 0 }, sb[8] = { 9000, 0, 0, 20000, 0, 0, 32767, 0 };
    ENGINE_acidrain.note_off(OP1_VOICE(0));
    CHECK(pt_synth_note(&ENGINE_acidrain, 36, 80, sq, 60) > 6000, "no sound from the square");
    ENGINE_acidrain.note_off(OP1_VOICE(0));
    CHECK(pt_synth_note(&ENGINE_acidrain, 36, 80, sb, 60) > 6000, "no sound with the sub");

    /* every knob and Shift word at both ends, low and high notes: the sanitizers catch overflows */
    for (int m = 0; m < 128; m++)
        for (int n = 12; n <= 120; n += 54) {
            int16_t e[8] = { 0 };
            for (int i = 0; i < 7; i++) e[i < 4 ? i : i + 1] = (int16_t)(m >> i & 1 ? 32767 : 0);
            pt_synth_note(&ENGINE_acidrain, n, 127, e, 40);
        }

    /* screen */
    SCREEN_acidrain.init(0);
    static const int16_t states[4][8] = { { 9000, 22000, 18000, 9000, 0, 0, 0, 0 }, { 9000, 22000, 18000, 9000, 0, 15000, 15000, 0 },
                                          { 0 }, { 32767, 32767, 32767, 32767, 0, 32767, 32767, 32767 } };
    static const char *labels[4] = { "defaults, a note a moment ago", "accented notes: bolt eyes, lightning, red rings",
                                     "all knobs min", "all max, Shift held" };
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) host_knobs[0][i] = states[s][i];
        host_shift = s == 3;
        for (int i = 0; i < 6; i++) host_voice_vel[i] = (int16_t)((s == 1 ? 127 : 80) << 8);
        for (int n = 0; n < 5; n++) {
            pitch(36 + n * 3);
            ENGINE_acidrain.note_on(OP1_VOICE(n % 2), states[s]);
            for (int b = 0; b < 6; b++) ENGINE_acidrain.render(OP1_VOICE(n % 2), out, states[s]);
            for (int f = 0; f < (n == 4 ? 5 : 14); f++) SCREEN_acidrain.update(0, 16);
        }
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
    }
    host_shift = 0;
    return pt_done();
}
