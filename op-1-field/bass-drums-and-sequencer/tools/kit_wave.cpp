// SPDX-License-Identifier: MIT
// Plays a drum kit's 24 keys with a preset's values, for make_drum_presets.py. Built with -DKIT_SOURCE='"../drums808/drums808.cpp"'
// and -DRENDER=drums808_render. Reads the values from the command line; writes 24 x FRAMES samples, mono, 44,100 Hz,
// 16 bits as the computer has them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include KIT_SOURCE

extern "C" const Op1fCard CARD = {};
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_more_get(const Op1fCard*, unsigned, unsigned, unsigned, int*) { return -1; }
extern "C" int op1f_more_set(const Op1fCard*, unsigned, unsigned, unsigned, int) { return -1; }
extern "C" void op1f_paint_box(void*, int, int, int, int, unsigned) {}
extern "C" void op1f_paint_line(void*, int, int, int, int, int, unsigned) {}
extern "C" int op1f_paint_text(void*, int, int, const char*, unsigned, int) { return 0; }
extern "C" void op1f_paint_block(void*, int, int, int, int, const unsigned short*, int, int) {}

int main(int argc, char** argv) {
    enum { FRAMES_OUT = 138 * 64 };                          // 0.2 s a drum
    static int more[64], out[2 * FRAMES], memory[VOICE_BYTES / 4];
    static short sound[FRAMES_OUT];
    for (int i = 1; i < argc && i <= 64; ++i) more[i - 1] = atoi(argv[i]);
    const int middle = 0x40000000, values[8] = {0, 0, middle, 1 << 29, 0, middle, 0, middle};
    for (unsigned key = 0; key < 24u; ++key) {
        memset(memory, 0, sizeof memory);
        Op1fDrumVoiceBlockMore b;
        memset(&b, 0, sizeof b);
        b.block.bytes = sizeof b; b.block.frames = FRAMES; b.block.rate = 88200; b.block.out = out; b.block.values = values;
        b.block.step = 1u << 27; b.block.velocity = 0x7f000000; b.block.state = memory; b.block.key = key;
        b.block.events = OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS;
        b.more = more; b.more_count = argc - 1;
        for (int n = 0; n < FRAMES_OUT; n += FRAMES / 2) {
            RENDER(&b.block);
            b.block.events = 0;
            for (int i = 0; i < FRAMES / 2; ++i) {           // two frames become one; the end fades over 10 ms
                const int left = FRAMES_OUT - n - i, s = ((out[4 * i] >> 16) + (out[4 * i + 2] >> 16)) / 2;
                sound[n + i] = (short)(left < 441 ? s * left / 441 : s);
            }
        }
        fwrite(sound, 2, FRAMES_OUT, stdout);
    }
    return 0;
}
