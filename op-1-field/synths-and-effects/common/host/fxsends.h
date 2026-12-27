// fxsends.h: tests of the per track sends. Include it after the effect.
#pragma once
#include <cstring>
// The four sends, the same check for each effect: `process` plays as the master's while four tracks of the tape play
// a tone each, and a live sound that is on no track. What the effect hears with a send down must be what it hears of a
// mix made without that much of the track. `values` are knob values with the mix at its most.
static void fx_mix_block(int* left, int* right, int at, const int* level, int live, double* state, double factor) {
    static const double hertz[4] = {110, 331, 777, 2090};
    for (int i = 0; i < 64; ++i) {
        const double t = (at + i) / (double)FX_RATE;
        double sum[2] = {0, 0};
        for (int k = 0; k < 4; ++k)
            for (int side = 0; side < 2; ++side) {
                const double v = 0.2 * std::sin(2 * M_PI * hertz[k] * t + side) * (k == 1 && side ? 0.3 : 1);
                fx::host_track[k][side * 64 + i] = (int)(v * 2147483647.0);
                sum[side] += v * level[k] / 100.0;
            }
        for (int side = 0; side < 2; ++side) state[side] += (sum[side] - state[side]) * factor;
        const double l = live ? 0.1 * std::sin(2 * M_PI * 1234 * t) : 0;
        left[i] = (int)((state[0] + l) * 2147483647.0);
        right[i] = (int)((state[1] + l) * 2147483647.0);
    }
}
static double fx_send_error(void (*process)(const Op1fEffectBlock*), void* memory_a, void* memory_b, const int* values, const int* send, unsigned place, unsigned tape, double factor, double* loudest) {
    int full[4] = {100, 100, 100, 100}, v[4];
    double state_a[2] = {0, 0}, state_b[2] = {0, 0}, worst = 0;
    std::vector<int> out_a, out_b;
    for (int i = 0; i < 4; ++i) v[i] = values[i];
    fx::host_tape_flags = tape;
    fx::host_tape_filter = (int)(factor * 2147483647.0);
    const int blocks = 700;
    memset(memory_a, 0, STATE_BYTES);
    memset(memory_b, 0, STATE_BYTES);
    for (int pass = 0; pass < 2; ++pass) {                 // first with the sends, then of the mix made without
        for (int b = 0; b < blocks; ++b) {
            int left[64], right[64];
            fx_mix_block(left, right, b * 64, pass ? send : full, 1, pass ? state_b : state_a, factor);
            int dry[64];
            for (int i = 0; i < 64; ++i) dry[i] = left[i];
            Op1fEffectBlockMore blk;
            const Op1fEffectBlock plain = {OP1F_EFFECT_BLOCK_MORE_BYTES, place, 64, left, right, v, 1, b == 0 ? 1u : 0u, FX_PERIOD_120, 1, pass ? memory_b : memory_a};
            blk.block = plain;
            blk.more = pass ? full : send;
            blk.more_count = 4;
            process(&blk.block);
            for (int i = 0; i < 64; ++i) (pass ? out_b : out_a).push_back((int)(left[i] / 2 - (values[4] ? dry[i] / 2 * (1 - 0.42 * std::fmin(1.0, 41.0 * (b * 64 + i + 1) / 32767)) : 0)));
        }
    }
    *loudest = 0;
    for (size_t i = 0; i < out_a.size(); ++i) {
        worst = std::fmax(worst, std::fabs(out_a[i] / 1073741824.0 - out_b[i] / 1073741824.0));
        *loudest = std::fmax(*loudest, std::fabs(out_b[i] / 1073741824.0));
    }
    fx::host_tape_flags = 0;
    return worst;
}
// `values` has five numbers: the four knobs, then 0 if the output at this mix is the wet sound alone,
// 1 if the dry sound stays under it as spew keeps it, 0.42 down once the input is open.
static void fx_check_sends(void (*process)(const Op1fEffectBlock*), void* memory_a, void* memory_b, const int* values) {
    const int sets[5][4] = {{0, 100, 100, 100}, {100, 40, 100, 100}, {0, 0, 0, 0}, {60, 0, 20, 82}, {100, 100, 100, 0}};
    double worst = 0, rough = 0, loud = 0, quietest = 1;
    for (int k = 0; k < 5; ++k) {
        const double off = fx_send_error(process, memory_a, memory_b, values, sets[k], OP1F_PLACE_MASTER, OP1F_TAPE_MOVES, k & 1 ? 0.6 : 1.0, &loud);
        const bool whole = k != 1 && k != 3;               // a send between the ends is held back in steps of 1/128
        (whole ? worst : rough) = std::fmax(whole ? worst : rough, off);
        quietest = std::fmin(quietest, loud);
    }
    HOST_CHECK(worst < 0.0006 && rough < 0.004 && quietest > 0.02, "sends: the effect hears the mix without what each track holds back (off by %.5f at most, %.5f between the ends, the sound at least %.2f)", worst, rough, quietest);
    const double stopped = fx_send_error(process, memory_a, memory_b, values, sets[2], OP1F_PLACE_MASTER, 0, 1.0, &loud);
    const double elsewhere = fx_send_error(process, memory_a, memory_b, values, sets[2], 0, OP1F_TAPE_MOVES, 1.0, &loud);
    HOST_CHECK(stopped > 0.02 && elsewhere > 0.02, "sends: with the tape still, and on a sound's own effect, nothing is held back");
}
// Shift and the knobs on the page.
static void fx_check_turns(int (*input)(const Op1fInput*), void (*frame)(const Op1fFrame*), const Op1fCard* card) {
    Op1fInput e = Op1fInput();
    e.bytes = sizeof e; e.what = OP1F_TURN; e.key = 2; e.turn = -512; e.mine = 1; e.shift = 1;
    Op1fFrame fr = {40, 1, 5000, 0, 0, 0, 0, card, 0, (void*)1};
    bool taken = true;
    for (int i = 0; i < 20; ++i) taken = taken && input(&e) != 0;
    frame(&fr);
    HOST_CHECK(taken && host_more[2] == 80 && host_more[0] == 100, "shift and the third knob: ten detents down is a send of 80 (%d)", host_more[2]);
    e.turn = -30000;
    for (int i = 0; i < 10; ++i) input(&e);
    frame(&fr);
    HOST_CHECK(host_more[2] == 0, "and it stops at 0");
    e.turn = 1024; e.shift = 0;
    const int plain = input(&e);
    e.shift = 1; e.mine = 0;
    const int away = input(&e);
    e.mine = 1; e.what = OP1F_DOWN;
    HOST_CHECK(!plain && !away && !input(&e), "without shift, on another page, or a key: the unit's");
    host_more[2] = 100;
    frame(&fr);
}
