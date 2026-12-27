/* Host test of acid seq: python3 build.py check acidseq. */
#include "harness/plugin_test.h"
#include "../../common/acidgen.h"
int  acidseq_key_down(int m, int note, int key, int shift);
void acidseq_key_up(int m, int key), acidseq_turn(int m, int knob, int delta), acidseq_tick(int m);
void acidseq_all_off(int m), acidseq_screen_draw(void *r, int m), acidseq_page(int m), acidseq_press(int m, int knob, int shift);

static void ticks(int m, int n) { for (int i = 0; i < n; i++) { acidseq_tick(m); CHECK(pt_seq_held[m] <= 2, "%d notes held at once", pt_seq_held[m]); } }
static void shot(const char *name) { pt_frame_start(); acidseq_screen_draw(host_raster(), 0); pt_frame(name); }
/* the notes of one bar (16 steps at 1/16) of what plays now */
static int bar(int m, int *notes)
{
    int n = 0;
    for (int i = 0; i < 96 * 4; i++) {
        int before = pt_seq_on[m];
        acidseq_tick(m);
        if (pt_seq_on[m] != before && n < 64) notes[n++] = pt_seq_last[m];
    }
    return n;
}
static int same(const int *a, int na, const int *b, int nb)
{
    if (na != nb) return 0;
    for (int i = 0; i < na; i++) if (a[i] != b[i]) return 0;
    return 1;
}

/* the ticks at which the first notes begin, from a fresh key press */
static int starts(int key, int *at, int most, int n)
{
    int found = 0;
    acidseq_key_down(0, 60, key, 0);
    for (int i = 0; i < n; i++) {
        int before = pt_seq_on[0];
        acidseq_tick(0);
        if (pt_seq_on[0] != before && found < most) at[found++] = i;
    }
    acidseq_key_up(0, key);
    return found;
}
/* swing, 64 steps, density and type: called on the play page at rate 1/32 */
static void swing_and_length(int render)
{
    static const struct { int turn, late; } swings[5] = { { 0, 0 }, { -25, 6 }, { -50, 12 }, { 25, -6 }, { 50, -12 } };
    int at[256], a[64], b[64], n, na, nb;
    acidseq_turn(0, 2, -1024);                        /* rate 1/16 */
    acidseq_page(0); acidseq_page(0);                 /* make */
    acidseq_key_down(0, 60, 20, 1); acidseq_key_up(0, 20);
    acidseq_turn(0, 0, 15 * 1024); acidseq_turn(0, 1, 60 * 1024);     /* type 25, density 100 % */
    acidseq_page(0);                                  /* feel */
    acidseq_turn(0, 1, -20 * 1024);                   /* no slides, so every step begins a note */
    for (int k = 0; k < 5; k++) {
        acidseq_turn(0, 3, swings[k].turn * 1024);
        n = starts(20, at, 256, 96 * 4);
        CHECK(n == 16, "swing %d: %d notes in a bar at 100 %%", 50 + swings[k].turn, n);
        for (int i = 0; i < n; i++)
            CHECK(at[i] == 24 * i + (i & 1 ? swings[k].late : 0), "swing %d: note %d at tick %d", 50 + swings[k].turn, i, at[i]);
        acidseq_turn(0, 3, -swings[k].turn * 1024);
    }
    /* turned about while it plays, then back to 50: on the beat again */
    acidseq_key_down(0, 60, 20, 0);
    for (int i = 0; i < 24 * 31; i++) { acidseq_turn(0, 3, (i % 7 - 3) * 9 * 1024); acidseq_tick(0); }
    acidseq_turn(0, 3, -100 * 1024); acidseq_turn(0, 3, 50 * 1024);
    ticks(0, 24);
    for (int i = 0; i < 96; i++) {
        int before = pt_seq_on[0];
        acidseq_tick(0);
        CHECK((pt_seq_on[0] != before) == (i % 24 == 0), "after turning swing the line is off the beat (tick %d)", i);
    }
    acidseq_key_up(0, 20);
    /* 64 steps: four bars, then the first again; the second bar is not the first */
    acidseq_page(0); acidseq_page(0); acidseq_page(0);               /* make */
    acidseq_turn(0, 2, 100 * 1024);
    acidseq_turn(0, 0, 25 * 1024);                    /* type 50, a riff */
    acidseq_key_down(0, 60, 20, 0);
    na = bar(0, a); nb = bar(0, b);
    CHECK(!same(a, na, b, nb), "64 steps: the second bar is the first again");
    if (render) {
        ticks(0, 40); shot("64 steps"); ticks(0, 96 * 8 - 40); } else ticks(0, 96 * 8);
    nb = bar(0, b);
    CHECK(same(a, na, b, nb), "64 steps: the line does not come round after four bars");
    acidseq_key_up(0, 20);
    /* density 0: the first step alone */
    acidseq_turn(0, 1, -60 * 1024);
    n = starts(20, at, 256, 96 * 16);
    CHECK(n == 1 && at[0] == 0, "density 0 %%: %d notes in 64 steps", n);
    /* every type at 50 % (17 on): its own rhythm, and no two types alike */
    acidseq_turn(0, 1, 25 * 1024); acidseq_turn(0, 0, -100 * 1024); acidseq_turn(0, 0, 16 * 1024);
    for (int type = 17; type <= 64; type++) {
        unsigned rhythm = 0;
        n = starts(20, at, 256, 96 * 4);
        for (int i = 0; i < n; i++) rhythm |= 1u << (at[i] / 24);
        CHECK(rhythm == (ag_kind(type)->rhythm | 1u), "type %d at 50 %%: rhythm %04x", type, rhythm);
        acidseq_turn(0, 0, 1024);
    }
}

int main(int argc, char **argv)
{
    pt_init();
    int render = argc > 1 && !strcmp(argv[1], "render");
    int a[64], b[64], c[64], na, nb, nc;
    if (render) shot("stopped");

    /* no key: nothing plays */
    ticks(0, 96);
    CHECK(pt_seq_on[0] == 0, "notes with no key held");
    /* hold a key: its line plays, a 16th a step, from the fixed root C2; type 17 (pulse) begins on the root */
    acidseq_key_down(0, 60, 7, 1);
    acidseq_turn(0, 0, 7 * 1024);
    CHECK(acidseq_key_down(0, 60, 7, 0) == 1, "a key is not taken");
    na = bar(0, a);
    CHECK(na >= 8 && na <= 16, "one bar at density 70 %%: %d notes", na);
    CHECK(a[0] == 36, "the first note is %d, not the root 36", a[0]);
    if (render) { ticks(0, 30); shot("running: key c1 held"); ticks(0, 96 * 4 - 30); }
    /* a second key: another line; let it go and the first is back */
    acidseq_key_down(0, 62, 9, 0);
    ticks(0, 96 * 4);                                 /* (change "step" joins mid bar: settle to the bar line) */
    nb = bar(0, b);
    CHECK(!same(a, na, b, nb), "the second key plays the same line as the first");
    acidseq_key_up(0, 9);
    ticks(0, 96 * 4);
    nc = bar(0, c);
    CHECK(same(a, na, c, nc), "the first key's line is not back after the second is let go");
    /* every key let go: it stops, nothing hangs */
    acidseq_key_up(0, 7);
    int before = pt_seq_on[0];
    ticks(0, 96);
    CHECK(pt_seq_held[0] == 0 && pt_seq_on[0] == before, "still playing with no key held");

    /* shift + key: chosen for the knobs, nothing plays; its steps are its own */
    before = pt_seq_on[0];
    acidseq_key_down(0, 65, 12, 1);
    ticks(0, 48);
    CHECK(pt_seq_on[0] == before, "shift + key played");
    acidseq_turn(0, 2, -12 * 1024);                   /* steps 4 on key 12 */
    acidseq_turn(0, 1, 15 * 1024);                    /* density 100 % on key 12 */
    acidseq_turn(0, 0, 15 * 1024);                    /* a jump type with short eighths: no ties */
    acidseq_key_down(0, 65, 12, 0);
    nb = bar(0, b);
    CHECK(nb == 16 && same(b, 4, b + 4, 4) && same(b, 4, b + 12, 4), "key 12: 4 steps, every one playing, should repeat four times a bar (%d notes)", nb);
    if (render) { ticks(0, 40); shot("a 4-step line on key f2"); ticks(0, 96 * 4 - 40); }
    acidseq_key_up(0, 12);
    acidseq_key_down(0, 60, 7, 0);
    nc = bar(0, c);
    CHECK(same(a, na, c, nc), "key 7's line changed when key 12's steps and density were turned");

    /* change "bar": the line playing finishes its round before the next begins */
    acidseq_page(0); acidseq_page(0); acidseq_page(0);
    acidseq_turn(0, 0, 1024);
    ticks(0, 24 * 3);                                 /* key 7 at its step 3 */
    acidseq_key_down(0, 62, 9, 0);
    int d[64], nd = 0;                                /* the 13 steps left of key 7's round: still key 7's notes (in c) */
    for (int i = 0; i < 24 * 13; i++) { int o = pt_seq_on[0]; acidseq_tick(0); if (pt_seq_on[0] != o) d[nd++] = pt_seq_last[0]; }
    CHECK(nd > 0 && nd <= nc && same(d, nd, c + nc - nd, nd), "change bar: the line playing did not finish its round");
    nb = bar(0, b);                                   /* from the bar line: key 9's line from its first step */
    acidseq_key_up(0, 7);
    ticks(0, 96 * 4);
    nc = bar(0, c);
    CHECK(same(b, nb, c, nc), "change bar: the new key's line did not begin on the loop's top");
    acidseq_turn(0, 0, -1024);

    /* latch: a tap starts a line and it goes on; shift + key stops it */
    acidseq_key_up(0, 9);
    acidseq_turn(0, 2, 1024);
    acidseq_key_down(0, 60, 3, 0); acidseq_key_up(0, 3);
    before = pt_seq_on[0];
    ticks(0, 96 * 2);
    CHECK(pt_seq_on[0] > before, "latch: the line stopped when the key was let go");
    if (render) shot("keys page, latch");
    acidseq_key_down(0, 60, 3, 1); acidseq_key_up(0, 3);
    before = pt_seq_on[0];
    ticks(0, 96);
    CHECK(pt_seq_held[0] == 0 && pt_seq_on[0] == before, "latch: shift + key did not stop it");
    acidseq_turn(0, 2, -1024);
    acidseq_page(0);

    /* generate: red press gives the chosen key another line and leaves the others; blue with shift, every key */
    acidseq_key_down(0, 60, 3, 0); na = bar(0, a); acidseq_key_up(0, 3);
    acidseq_key_down(0, 60, 5, 0); nb = bar(0, b); acidseq_key_up(0, 5);
    acidseq_key_down(0, 60, 3, 1); acidseq_key_up(0, 3);
    acidseq_press(0, 3, 0);
    acidseq_key_down(0, 60, 3, 0); nc = bar(0, c); acidseq_key_up(0, 3);
    CHECK(!same(a, na, c, nc), "red press: the chosen key kept its line");
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(same(b, nb, c, nc), "red press changed another key's line");
    acidseq_press(0, 0, 1);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(!same(b, nb, c, nc), "shift + blue press: key 5 kept its line");
    /* undo: blue press takes the last change back; previous: white press brings back the line before */
    acidseq_press(0, 0, 0);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(same(b, nb, c, nc), "undo: key 5 did not get its line back");
    acidseq_press(0, 3, 0);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(!same(b, nb, c, nc), "red press: key 5 kept its line");
    acidseq_press(0, 2, 0);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(same(b, nb, c, nc), "white press: key 5's line before did not come back");
    for (int i = 0; i < 4; i++) acidseq_press(0, 3, 0);          /* four new lines and a whole turn of steps: five changes */
    acidseq_turn(0, 2, -3 * 1024); acidseq_turn(0, 2, -5 * 1024);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(!same(b, nb, c, nc), "four presses and a turn left the line as it was");
    for (int i = 0; i < 9; i++) acidseq_press(0, 0, 0);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    CHECK(same(b, nb, c, nc), "five undos did not take back the last five changes, and only those");
    /* root "key": the line plays from the held key's note */
    acidseq_key_down(0, 60, 5, 0); nb = bar(0, b); acidseq_key_up(0, 5);
    acidseq_page(0); acidseq_page(0);
    acidseq_turn(0, 0, -1024);
    acidseq_key_down(0, 60, 5, 0); nc = bar(0, c); acidseq_key_up(0, 5);
    for (int i = 0; i < nb; i++) b[i] += 60 - 36;
    CHECK(nc > 0 && same(b, nb, c, nc), "root key: the line does not play from the held key's note");
    if (render) { acidseq_key_down(0, 60, 5, 0); ticks(0, 60); shot("play page, root key"); acidseq_key_up(0, 5); }
    acidseq_turn(0, 0, 1024);
    /* rate 1/32 */
    acidseq_turn(0, 2, 1024);
    acidseq_key_down(0, 60, 7, 0);
    before = pt_seq_on[0];
    ticks(0, 96 * 4);
    CHECK(pt_seq_on[0] - before > 16, "1/32: only %d notes in a bar", pt_seq_on[0] - before);
    acidseq_key_up(0, 7);
    /* drum mode untouched */
    CHECK(pt_seq_on[1] == 0, "the synth sequencer played in drum mode");
    /* every scale and octave setting, auto on, at the top and bottom of the keyboard, over all 24 keys: notes stay
     * in range, none hang */
    acidseq_turn(1, 0, -1024);                        /* page 1 (make) in drum mode: nothing to do; root to key below */
    acidseq_page(1); acidseq_page(1); acidseq_turn(1, 0, -1024);
    acidseq_page(1); acidseq_turn(1, 1, 1024); acidseq_page(1);
    for (int t = 0; t < 24; t++) {
        acidseq_key_down(1, t & 1 ? 127 : 0, t, 0);
        acidseq_turn(1, 0, 7 * 1024); acidseq_turn(1, 3, t & 4 ? 1024 : -1024);
        acidseq_page(1); acidseq_page(1); acidseq_turn(1, 3, t & 8 ? 1024 : -1024); acidseq_turn(1, 1, t & 2 ? 12 * 1024 : -12 * 1024);
        acidseq_page(1); acidseq_page(1);
        ticks(1, 96 * 4);
        CHECK(pt_seq_last[1] >= 0 && pt_seq_last[1] <= 127, "note %d out of range", pt_seq_last[1]);
        acidseq_key_up(1, t);
    }
    acidseq_all_off(1);
    CHECK(pt_seq_held[1] == 0, "all off left a note on");
    swing_and_length(render);
    /* the picture goes past under Clawd: every part of the way, in long and short loops, keeps to the screen */
    acidseq_key_down(0, 60, 2, 0);
    for (int steps = 64; steps >= 1; steps = steps * 2 / 3) {
        acidseq_turn(0, 2, -100 * 1024); acidseq_turn(0, 2, (steps - 1) * 1024);
        acidseq_turn(0, 1, 100 * 1024);
        for (int i = 0; i < 24 * 66 / 5; i++) { ticks(0, 5); pt_frame_start(); acidseq_screen_draw(host_raster(), 0); }
    }
    acidseq_key_up(0, 2);
    CHECK(pt_lines_on_screen(), "screen: lines off the screen");
    return pt_done();
}
