// SPDX-License-Identifier: MIT
// The base's more values on a PC, for the drum kits' tests: eight drum sounds' worth, at their starts, set and read as
// the base does. Include it after the engine.
#pragma once
static int more_values[8][64], more_refused;
static void more_start() {
    for (int s = 0; s < 8; ++s)
        for (int i = 0; i < 64; ++i) more_values[s][i] = i == panel::PRESET ? 1 : i == panel::TUNE ? 0 : 50;
}
extern "C" int op1f_more_get(const Op1fCard*, unsigned, unsigned place, unsigned index, int* out) {
    if (place < OP1F_PLACE_DRUM || place >= OP1F_PLACE_DRUM + 8u || index >= 64u) return -1;
    *out = more_values[place - OP1F_PLACE_DRUM][index];
    return 0;
}
extern "C" int op1f_more_set(const Op1fCard*, unsigned, unsigned place, unsigned index, int value) {
    const int low = index == panel::PRESET ? 1 : index == panel::TUNE ? -12 : 0, high = index == panel::PRESET ? 5 : index == panel::TUNE ? 12 : 100;
    if (place < OP1F_PLACE_DRUM || place >= OP1F_PLACE_DRUM + 8u || index >= 64u || value < low || value > high) { ++more_refused; return -1; }
    more_values[place - OP1F_PLACE_DRUM][index] = value;
    return 0;
}
// One turn of a knob by `steps`, as the base hands it with the page up.
static int more_turn(int (*input)(const Op1fInput*), unsigned knob, int steps, bool shift) {
    Op1fInput e;
    memset(&e, 0, sizeof e);
    e.bytes = sizeof e; e.what = OP1F_TURN; e.key = knob; e.turn = steps * 1024; e.mode = 1; e.shift = shift; e.mine = 1;
    return input(&e);
}
