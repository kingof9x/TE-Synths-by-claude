/* Host test of timestretch: `python3 build.py check timestretch` (ASan + UBSan). With "render": screen frames. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_timestretch;
extern const op1_screen_t SCREEN_timestretch;
extern int32_t ts_host_beat_len;
#define E ENGINE_timestretch
#define N 44100                                     /* a 1 s recording: 441 Hz, so a cycle is 100 samples */
static int16_t smp[OP1_SAMPLE_GUARD + N + 512];       /* the length is known to 256 samples (the peak table) */
static struct { int16_t *d; int16_t p[OP1_PEAK_BUCKETS]; } sb;
static int16_t out[OP1_BLOCK];

static int peak_of(void) { int p = 0; for (int i = 0; i < OP1_BLOCK; i++) if (abs(out[i]) > p) p = abs(out[i]); return p; }
/* a note on voice 0 for `blocks` blocks: -> cycles heard; *peak the loudest sample of the last block */
static int play(int midi, const int16_t *k, int blocks, int *peak)
{
    int n = 0, last = 0;
    for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(midi, OP1_VOICE_RATE);
    host_voice_vel[0] = 127 << 8;
    E.note_on(OP1_VOICE(0), k);
    for (int b = 0; b < blocks; b++) {
        E.render(OP1_VOICE(0), out, k);
        for (int i = 0; i < OP1_BLOCK; i++) { int s = out[i] > 800 ? 1 : out[i] < -800 ? 0 : last; if (s && !last) n++; last = s; }
    }
    if (peak) *peak = peak_of();
    return n;
}
static int32_t beat(int bpm) { return (int32_t)(2646000.0 / bpm * 16384); }

int main(int argc, char **argv)
{
    pt_init();
    /* start, end, pitch 0, tempo 120; then the Shift words: play, reverse, mode (20000: once / on / stretch) */
    int16_t rep[8] = { 0, 32767, 16384, 13107, 0, 0, 0, 5000 }, str[8] = { 0, 32767, 16384, 13107, 0, 0, 0, 20000 };
    int pk;

    play(69, str, 10, &pk);
    CHECK(pk == 0, "sound without a recording (%d)", pk);

    for (int i = 0; i < N; i++) smp[OP1_SAMPLE_GUARD + i] = (int16_t)lrint(12000 * sin(2 * M_PI * i / 100.0));
    sb.d = smp;
    for (int i = 0; i < OP1_PEAK_BUCKETS; i++) sb.p[i] = i < (N + 255) / 256 ? 12000 : 0;
    host_sample_buffer[0] = (const uint8_t *)&sb;
    ts_host_beat_len = beat(120);

    /* 300 blocks are 0.435 s: 192 cycles of 441 Hz */
    int c = play(69, rep, 300, &pk);
    CHECK(c > 188 && c < 196 && pk > 8000, "repitch at the A key and the recording's tempo: %d cycles (192), peak %d", c, pk);
    c = play(69, str, 300, &pk);
    CHECK(c > 186 && c < 198 && pk > 6000, "stretch at the A key and the recording's tempo: %d cycles (192), peak %d", c, pk);
    c = play(81, str, 300, 0);
    CHECK(c > 374 && c < 394, "stretch an octave up: %d cycles (384)", c);
    int16_t up7[8] = { 0, 32767, (int16_t)(16384 + 7 * 683), 13107, 0, 0, 0, 20000 };
    c = play(69, up7, 300, 0);
    CHECK(c > 280 && c < 296, "pitch +7 semitones: %d cycles (288)", c);

    /* the OP-1 at 240 bpm, the recording at 120: repitch plays an octave up, stretch keeps the pitch */
    ts_host_beat_len = beat(240);
    c = play(69, rep, 300, 0);
    CHECK(c > 376 && c < 392, "repitch at twice the tempo: %d cycles (384)", c);
    c = play(69, str, 300, 0);
    CHECK(c > 184 && c < 200, "stretch at twice the tempo changed the pitch: %d cycles (192)", c);
    /* ... and is through the recording in half the time: play once stops after 0.5 s, not before 0.4 s */
    int16_t once[8] = { 0, 32767, 16384, 13107, 0, 20000, 0, 20000 };
    play(69, once, 270, &pk);
    CHECK(pk > 3000, "play once at twice the tempo stopped before 0.4 s");
    play(69, once, 400, &pk);
    CHECK(pk == 0, "play once at twice the tempo still sounds after 0.58 s (%d)", pk);
    ts_host_beat_len = beat(120);
    play(69, once, 760, &pk);
    CHECK(pk == 0, "play once still sounds after 1.1 s (%d)", pk);
    int16_t once_rep[8] = { 0, 32767, 16384, 13107, 0, 20000, 20000, 5000 };
    play(69, once_rep, 760, &pk);
    CHECK(pk == 0, "play once, reversed, repitch still sounds after 1.1 s (%d)", pk);
    /* a loop keeps going */
    play(69, rep, 2000, &pk);
    CHECK(pk > 3000, "a loop stopped (%d)", pk);

    /* every knob and Shift word at both ends, low and high notes, slow and fast tempo: the sanitizers catch overflows */
    for (int t = 0; t < 2; t++) {
        ts_host_beat_len = beat(t ? 300 : 30);
        for (int m = 0; m < 128; m++)
            for (int n = 12; n <= 120; n += 54) {
                int16_t e[8] = { 0 };
                for (int i = 0; i < 7; i++) e[i < 4 ? i : i + 1] = (int16_t)(m >> i & 1 ? 32767 : 0);
                play(n, e, 40, 0);
            }
    }
    ts_host_beat_len = beat(120);

    /* screen */
    SCREEN_timestretch.init(0);
    for (int i = 0; i < N; i++) smp[OP1_SAMPLE_GUARD + i] = (int16_t)(smp[OP1_SAMPLE_GUARD + i] * (0.25 + 0.75 * fabs(sin(i * 0.00031)) * exp(-(i % 5500) / 3000.0)));
    for (int i = 0; i < (N + 255) / 256; i++) { int m = 0; for (int j = 0; j < 256 && i * 256 + j < N; j++) if (abs(smp[OP1_SAMPLE_GUARD + i * 256 + j]) > m) m = abs(smp[OP1_SAMPLE_GUARD + i * 256 + j]); sb.p[i] = (int16_t)m; }
    static const int16_t states[4][8] = { { 3000, 29000, 16384, 13107, 0, 0, 0, 20000 }, { 14000, 21000, 20000, 20000, 0, 0, 0, 5000 },
                                          { 0, 32767, 16384, 13107, 0, 20000, 20000, 20000 }, { 0, 32767, 16384, 13107 } };
    static const char *labels[4] = { "a wide loop, stretch, playing", "a narrow loop, repitch: a smaller Clawd", "Shift held", "no recording" };
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) host_knobs[0][i] = states[s][i];
        host_shift = s == 2;
        if (s == 3) host_sample_buffer[0] = 0;
        play(69, states[s], 150, 0);
        for (int f = 0; f < 31; f++) SCREEN_timestretch.update(0, 16);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
    }
    host_shift = 0;
    return pt_done();
}
