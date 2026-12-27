/* The host test shared by the drum kit plugins (808 drums, 909 drums): define ENGINE and SCREEN, include this after
 * harness/plugin_test.h, and call dkt_run from main. */
static int16_t dkt_out[OP1_BLOCK];
static int dkt_peak(void) { int p = 0; for (int i = 0; i < OP1_BLOCK; i++) if (abs(dkt_out[i]) > p) p = abs(dkt_out[i]); return p; }
static void dkt_hit(int vi, int midi, const int16_t *k)
{
    for (int i = 0; i < 128; i++) host_pitch_inc[i] = pt_inc(midi, OP1_VOICE_RATE);
    host_voice_vel[vi] = 127 << 8;
    ENGINE.note_on(OP1_VOICE(vi), k);
}
/* peak over `blocks` blocks of voice vi */
static int dkt_run_voice(int vi, const int16_t *k, int blocks)
{
    int peak = 0;
    for (int b = 0; b < blocks; b++) { ENGINE.render(OP1_VOICE(vi), dkt_out, k); if (dkt_peak() > peak) peak = dkt_peak(); }
    return peak;
}

#ifndef DKT_SHOTS
#define DKT_SHOTS 4                     /* how many screens are drawn, the last with every knob at its top */
#endif
static int dkt_run(int argc, char **argv, const char *const *labels, const int *keys)
{
    pt_init();
    int16_t k[8] = { 16384, 16384, 16384, 16384 };

    memset(host_voice_mem, 0x5A, sizeof host_voice_mem);
    ENGINE.render(OP1_VOICE(0), dkt_out, k);
    CHECK(dkt_peak() == 0, "sound from a voice before its first note");

    /* every key, in three octaves: it is found, it sounds, it is silent again within 11 s, and the screen names it */
    for (int oct = -1; oct <= 1; oct++)
        for (int key = 0; key < 24; key++) {
            dkt_hit(0, 53 + key + oct * 24, k);
            int p = dkt_run_voice(0, k, 60);
            CHECK(dk_last == key, "note %d played key %d, not %d", 53 + key + oct * 24, dk_last, key);
            CHECK(p > 2500, "key %d is too quiet (%d)", key, p);
            CHECK(p < 32767, "key %d clips (%d)", key, p);
            dkt_run_voice(0, k, 7600);
            ENGINE.render(OP1_VOICE(0), dkt_out, k);
            CHECK(dkt_peak() == 0, "key %d still sounds after 11 s (%d)", key, dkt_peak());
        }
    /* a pitch bent a little still finds its key */
    for (int i = 0; i < 128; i++) host_pitch_inc[i] = (int32_t)(pt_inc(60, OP1_VOICE_RATE) * 1.02);
    ENGINE.note_on(OP1_VOICE(0), k); dkt_run_voice(0, k, 2);
    CHECK(dk_last == 7, "a note bent up a third of a semitone changed its key (%d)", dk_last);

    /* choke: a closed hat (C, key 7) closes a ringing open hat (D, key 9) */
    dkt_hit(0, 53 + 9, k); dkt_run_voice(0, k, 40);
    int ringing = dkt_run_voice(0, k, 4);
    dkt_hit(1, 53 + 7, k); dkt_run_voice(1, k, 1);
    dkt_run_voice(0, k, 30);
    int closed = dkt_run_voice(0, k, 4);
    CHECK(ringing > 500 && closed < ringing / 20, "a closed hat does not close the open hat (%d, then %d)", ringing, closed);

    /* decay: longer at the top of the knob */
    int16_t shortk[8] = { 16384, 0, 16384, 16384 }, longk[8] = { 16384, 32767, 16384, 16384 };
    dkt_hit(0, 53, shortk); dkt_run_voice(0, shortk, 100); int a = dkt_run_voice(0, shortk, 4);
    dkt_hit(0, 53, longk); dkt_run_voice(0, longk, 100); int b = dkt_run_voice(0, longk, 4);
    CHECK(b > a * 4 + 100, "the decay knob does not lengthen the kick (%d, %d)", a, b);

    /* every knob at both ends on every key: the sanitizers catch overflows */
    for (int m = 0; m < 16; m++)
        for (int key = 0; key < 24; key++) {
            int16_t e[8] = { 0 };
            for (int i = 0; i < 4; i++) e[i] = (int16_t)(m >> i & 1 ? 32767 : 0);
            dkt_hit(key % 6, 53 + key, e); dkt_run_voice(key % 6, e, 30);
        }
    for (int v = 0; v < 6; v++) dkt_run_voice(v, k, 9000);

    /* screen */
    SCREEN.init(0);
    for (int s = 0; s < DKT_SHOTS; s++) {
        for (int i = 0; i < 4; i++) host_knobs[0][i] = s == DKT_SHOTS - 1 ? 32767 : 16384;
        dkt_hit(0, 53 + keys[s], host_knobs[0]);
        dkt_run_voice(0, host_knobs[0], 3);
        for (int f = 0; f < 4; f++) SCREEN.update(0, 16);
        CHECK(pt_nlines > 0 && pt_lines_on_screen(), "screen (%s): no lines, or lines off the screen", labels[s]);
        if (argc > 1 && !strcmp(argv[1], "render")) pt_frame(labels[s]);
        dkt_run_voice(0, host_knobs[0], 9000);
    }
    return pt_done();
}
