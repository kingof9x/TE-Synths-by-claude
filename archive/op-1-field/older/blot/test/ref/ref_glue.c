/* op1r's original blot DSP (its C path, as op1r's own host builds use it), driven the way op1r's firmware drives it:
 * note_on, then render per block with the block's pitch increments in OP1_PITCH_INC. blot_ref_part.c is the part of
 * op1r-src's synth_sdk/plugins/blot/blot.c before its engine table, copied by run_host_test.py.
 * Copyright (C) 2026 the op1-acid contributors. GPL-3.0-or-later (see blot/NOTICE). */
#include <string.h>
#include "blot_ref_part.c"

int32_t ref_inc[OP1_BLOCK];
int16_t ref_vel[OP1_VOICES];
uint32_t ref_voices[OP1_VOICES * OP1_VOICE_SIZE / 4];

void ref_reset(void)
{
    memset(ref_voices, 0, sizeof ref_voices);
    memset(ref_vel, 0, sizeof ref_vel);
}

void ref_note_on(int voice, int midi_velocity)
{
    ref_vel[voice] = (int16_t)(midi_velocity << 8);
    ac_note_on((char *)ref_voices + voice * OP1_VOICE_SIZE, 0);
}

/* params: op1r's eight words: 0 cutoff, 1 reso, 2 env mod, 3 decay, 4 (selector), 5 wave, 6 accent, 7 drive */
void ref_render(int voice, int16_t *out, const int16_t *params, int32_t step)
{
    for (int n = 0; n < OP1_BLOCK; n++) ref_inc[n] = step;
    ac_render((char *)ref_voices + voice * OP1_VOICE_SIZE, out, params);
}
