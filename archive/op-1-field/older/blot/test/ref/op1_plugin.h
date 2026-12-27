/* A stand-in for op1r's synth_sdk/op1_plugin.h, just enough to compile the DSP half of op1r's original blot.c on a PC
 * (blot/test/run_host_test.py copies that half out of a checkout of op1r-src). The voice objects, the velocity words
 * and the per-sample pitch increments are plain arrays here, filled by ref_glue.c.
 * Copyright (C) 2026 the op1-acid contributors. GPL-3.0-or-later (see blot/NOTICE). op1_voice_vel_gain follows op1r's. */
#ifndef BLOT_TEST_OP1_PLUGIN_H
#define BLOT_TEST_OP1_PLUGIN_H
#include <stdint.h>

#define OP1_BLOCK        128
#define OP1_VOICES       6
#define OP1_VOICE_RATE   88200
#define OP1_VOICE_SIZE   0x24u

extern int32_t ref_inc[OP1_BLOCK];
extern int16_t ref_vel[OP1_VOICES];
extern uint32_t ref_voices[OP1_VOICES * OP1_VOICE_SIZE / 4];

#define OP1_PITCH_INC    ((const int32_t *)ref_inc)
#define OP1_VOICE_BASE   ((uintptr_t)ref_voices)

static inline int op1_voice_index(const void *self)
{ return (int)(((uintptr_t)self - (uintptr_t)OP1_VOICE_BASE) / OP1_VOICE_SIZE); }
static inline int32_t op1_voice_vel_gain(const void *self)
{
    int32_t v = ref_vel[op1_voice_index(self)] >> 8;
    return v > 0 && v <= 127 ? v * 258 : 32767;
}
#endif
